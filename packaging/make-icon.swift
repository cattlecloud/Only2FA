#!/usr/bin/env swift
// Copyright (c) 2026 CattleCloud LLC
// SPDX-License-Identifier: BSD-3-Clause

//
// Draws the Only2FA app icon at every size macOS wants and writes an
// .iconset directory. `iconutil` turns that into the .icns the bundle uses.
//
// Style follows onlylogins: dark roast surface, cream ink, brass accent.
//

import AppKit
import Foundation

let arguments = CommandLine.arguments
guard arguments.count == 2 else {
    FileHandle.standardError.write(Data("usage: make-icon.swift <iconset-dir>\n".utf8))
    exit(1)
}

let outputDirectory = URL(fileURLWithPath: arguments[1], isDirectory: true)
try? FileManager.default.removeItem(at: outputDirectory)
try FileManager.default.createDirectory(at: outputDirectory, withIntermediateDirectories: true)

private extension NSColor {
    convenience init(hex: UInt32) {
        self.init(
            srgbRed: CGFloat((hex >> 16) & 0xff) / 255,
            green: CGFloat((hex >> 8) & 0xff) / 255,
            blue: CGFloat(hex & 0xff) / 255,
            alpha: 1
        )
    }
}

private let background = NSColor(hex: 0x16120c)
private let border = NSColor(hex: 0x3d3427)
private let brass = NSColor(hex: 0xe0a04a)
private let cream = NSColor(hex: 0xf0e6d2)

/// Renders the icon into a fresh bitmap at `pixels` square.
private func render(pixels: Int) -> Data {
    guard let rep = NSBitmapImageRep(
        bitmapDataPlanes: nil,
        pixelsWide: pixels,
        pixelsHigh: pixels,
        bitsPerSample: 8,
        samplesPerPixel: 4,
        hasAlpha: true,
        isPlanar: false,
        colorSpaceName: .deviceRGB,
        bytesPerRow: 0,
        bitsPerPixel: 0
    ), let context = NSGraphicsContext(bitmapImageRep: rep) else {
        fatalError("could not create \(pixels)px bitmap")
    }

    rep.size = NSSize(width: pixels, height: pixels)
    NSGraphicsContext.saveGraphicsState()
    NSGraphicsContext.current = context
    defer { NSGraphicsContext.restoreGraphicsState() }

    let side = CGFloat(pixels)

    // Rounded square with the transparent margin macOS icons expect.
    let inset = side * 0.095
    let frame = NSRect(x: inset, y: inset, width: side - inset * 2, height: side - inset * 2)
    let path = NSBezierPath(
        roundedRect: frame,
        xRadius: frame.width * 0.225,
        yRadius: frame.width * 0.225
    )

    background.setFill()
    path.fill()

    border.setStroke()
    path.lineWidth = max(1, side * 0.006)
    path.stroke()

    // "O2", first glyph in brass, second in cream, tight tracking.
    let fontSize = side * 0.46
    let font = NSFont.systemFont(ofSize: fontSize, weight: .bold)
    let tracking = -side * 0.018

    let mark = NSMutableAttributedString(
        string: "O",
        attributes: [
            .font: font,
            .foregroundColor: brass,
            .kern: tracking,
        ]
    )
    mark.append(NSAttributedString(
        string: "2",
        attributes: [
            .font: font,
            .foregroundColor: cream,
            .kern: tracking,
        ]
    ))

    let markSize = mark.size()
    let origin = NSPoint(
        x: (side - markSize.width) / 2,
        y: (side - markSize.height) / 2
    )
    mark.draw(at: origin)

    guard let png = rep.representation(using: .png, properties: [:]) else {
        fatalError("could not encode \(pixels)px icon")
    }
    return png
}

let variants: [(name: String, pixels: Int)] = [
    ("icon_16x16.png", 16),
    ("icon_16x16@2x.png", 32),
    ("icon_32x32.png", 32),
    ("icon_32x32@2x.png", 64),
    ("icon_128x128.png", 128),
    ("icon_128x128@2x.png", 256),
    ("icon_256x256.png", 256),
    ("icon_256x256@2x.png", 512),
    ("icon_512x512.png", 512),
    ("icon_512x512@2x.png", 1024),
]

for variant in variants {
    let url = outputDirectory.appendingPathComponent(variant.name)
    try render(pixels: variant.pixels).write(to: url)
}

print("wrote \(variants.count) icon sizes to \(outputDirectory.path)")
