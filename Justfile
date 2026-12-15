# Copyright (c) 2026 CattleCloud LLC
# SPDX-License-Identifier: BSD-3-Clause

set shell := ["bash", "-u", "-c"]

# export environment variables
export GOBIN := `echo $PWD/.bin`

# print available commands
[private]
default:
    @just --list

# install local development tools
[group('bootstrap')]
init:
    go install github.com/shoenig/just-files@v0.1.5

# preview the static website
[group('web')]
site port="8000":
    @echo "open http://localhost:{{ port }}/only2fa/"
    PORT={{ port }} $GOBIN/just-files "/only2fa/:{{ justfile_directory() }}/Website"
