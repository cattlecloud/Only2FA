# Only2FA Website assets

Static pages served by the reverse proxy under `https://onlylogins.net/only2fa/`.
No build step.

| URL | File |
| --- | --- |
| `/only2fa/` | `index.html` |
| `/only2fa/privacy` | `privacy/index.html` |
| `/only2fa/support` | `support/index.html` |
| `/only2fa/age-suitability` | `age-suitability/index.html` |

Preview locally under the production path:

```sh
just init
just site
# open http://localhost:8000/only2fa/
```

`just init` runs once and installs `just-files` into the local `.bin/`
directory (requires Go). `just site` runs that binary with `/only2fa/` mapped
to this directory. `just site 8001` uses a different port. Do not open `/`; the
assets live under `/only2fa/`.
