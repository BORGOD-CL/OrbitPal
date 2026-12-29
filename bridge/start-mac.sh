#!/bin/bash
set -eu
cd "$(dirname "$0")"
case "${1:-}" in codex|qoder) ;; *) echo 'Use start-mac.sh codex or start-mac.sh qoder';exit 1;;esac
if ! test -x .venv/bin/python; then
    if command -v uv >/dev/null; then uv venv --python 3.12 .venv; else python3 -m venv .venv; fi
fi
if command -v uv >/dev/null; then
    uv pip install --python .venv/bin/python pyserial==3.5 numpy
else
    .venv/bin/python -m pip install pyserial==3.5 numpy
fi
if ! test -x VoiceDraft || test VoiceDraft.swift -nt VoiceDraft;then
    swiftc VoiceDraft.swift -o VoiceDraft
fi
if [[ $(sw_vers -productVersion | cut -d. -f1) -ge 26 ]];then
    swiftc -parse-as-library LocalSpeech.swift -o LocalSpeech || echo 'LocalSpeech unavailable'
fi
export WATCH_INSTALL_FALLBACK=1
exec .venv/bin/python talk.py "$@"
