#!/usr/bin/env bash

# Fail before any no-match branch can mask a missing search engine.
if ! printf 'ok\n' | rg --multiline --pcre2 -q '(?=ok)ok'; then
    echo "Repository checks require ripgrep (rg) with multiline and PCRE2 support." >&2
    exit 1
fi
