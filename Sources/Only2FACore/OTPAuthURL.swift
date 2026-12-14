// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

import Foundation

/// Parsed add-sheet input. Normally a bare Base32 secret; an `otpauth://`
/// URL is also accepted for compatibility.
public struct OTPAuthURL: Equatable, Sendable {
    public enum ParseError: LocalizedError, Equatable, Sendable {
        case emptyInput
        case malformedURL
        case unsupportedScheme
        case unsupportedType(String)
        case missingSecret
        case invalidSecret
        case invalidAlgorithm
        case invalidDigits
        case invalidPeriod

        public var errorDescription: String? {
            switch self {
            case .emptyInput:
                return "Paste a setup key."
            case .malformedURL:
                return "That setup link couldn't be read."
            case .unsupportedScheme:
                return "That doesn't look like a setup key or setup link."
            case .unsupportedType(let type):
                return "Only TOTP accounts are supported, not \(type)."
            case .missingSecret:
                return "That setup link is missing its key."
            case .invalidSecret:
                return "That setup key isn't valid."
            case .invalidAlgorithm:
                return "Only SHA-1, SHA-256, and SHA-512 are supported."
            case .invalidDigits:
                return "Digits must be between 6 and 8."
            case .invalidPeriod:
                return "The period must be between 1 and 600 seconds."
            }
        }
    }

    public let issuer: String
    public let name: String
    public let secret: String
    public let algorithm: Account.Algorithm
    public let digits: Int
    public let period: Int

    public init(
        issuer: String,
        name: String,
        secret: String,
        algorithm: Account.Algorithm = .sha1,
        digits: Int = 6,
        period: Int = 30
    ) {
        self.issuer = issuer
        self.name = name
        self.secret = secret
        self.algorithm = algorithm
        self.digits = digits
        self.period = period
    }

    public static func parse(_ raw: String) throws -> OTPAuthURL {
        let input = raw.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !input.isEmpty else { throw ParseError.emptyInput }

        if input.lowercased().hasPrefix("otpauth://") {
            return try parseURL(input)
        }
        guard !input.contains("://") else { throw ParseError.unsupportedScheme }

        return OTPAuthURL(issuer: "", name: "", secret: try normalizeSecret(input))
    }

    private static func parseURL(_ input: String) throws -> OTPAuthURL {
        guard let components = URLComponents(string: input) else { throw ParseError.malformedURL }
        guard components.scheme?.lowercased() == "otpauth" else { throw ParseError.unsupportedScheme }

        let host = components.host?.lowercased() ?? ""
        guard host == "totp" else {
            throw ParseError.unsupportedType(host.isEmpty ? "unknown" : host.uppercased())
        }

        var query: [String: String] = [:]
        for item in components.queryItems ?? [] {
            let key = item.name.lowercased()
            if query[key] == nil { query[key] = item.value ?? "" }
        }

        guard let rawSecret = query["secret"], !rawSecret.isEmpty else { throw ParseError.missingSecret }

        var issuer = query["issuer"]?.trimmingCharacters(in: .whitespacesAndNewlines) ?? ""
        let encodedPath = components.percentEncodedPath
        let path = encodedPath.removingPercentEncoding ?? encodedPath
        let label = (path.hasPrefix("/") ? String(path.dropFirst()) : path)
            .trimmingCharacters(in: .whitespacesAndNewlines)

        var name = label
        if let colon = label.firstIndex(of: ":") {
            let prefix = String(label[..<colon]).trimmingCharacters(in: .whitespaces)
            name = String(label[label.index(after: colon)...]).trimmingCharacters(in: .whitespaces)
            if issuer.isEmpty { issuer = prefix }
        }

        let algorithmName = (query["algorithm"] ?? "SHA1")
            .uppercased()
            .replacingOccurrences(of: "-", with: "")
        let algorithm: Account.Algorithm
        switch algorithmName {
        case "SHA1": algorithm = .sha1
        case "SHA256": algorithm = .sha256
        case "SHA512": algorithm = .sha512
        default: throw ParseError.invalidAlgorithm
        }

        let digits: Int
        if let rawDigits = query["digits"] {
            guard let value = Int(rawDigits), (6...8).contains(value) else { throw ParseError.invalidDigits }
            digits = value
        } else {
            digits = 6
        }

        let period: Int
        if let rawPeriod = query["period"] {
            guard let value = Int(rawPeriod), (1...600).contains(value) else { throw ParseError.invalidPeriod }
            period = value
        } else {
            period = 30
        }

        return OTPAuthURL(
            issuer: issuer,
            name: name,
            secret: try normalizeSecret(rawSecret),
            algorithm: algorithm,
            digits: digits,
            period: period
        )
    }

    private static func normalizeSecret(_ raw: String) throws -> String {
        let cleaned = raw.uppercased().filter { !$0.isWhitespace && $0 != "-" && $0 != "=" }
        guard !cleaned.isEmpty else { throw ParseError.invalidSecret }

        let valid = cleaned.allSatisfy { character in
            (character >= "A" && character <= "Z") || (character >= "2" && character <= "7")
        }
        guard valid else { throw ParseError.invalidSecret }

        guard let data = try? Base32.decode(cleaned), !data.isEmpty else {
            throw ParseError.invalidSecret
        }
        return cleaned
    }
}
