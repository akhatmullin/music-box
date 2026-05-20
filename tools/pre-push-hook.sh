#!/bin/sh
# Music Box pre-push hook — validates the full MIDI library before a push.
#
# Runs on the whole library (not just pushed files) so the remote always
# receives a fully valid collection.
#
# Install once (from the repo root):
#   ln -sf ../../tools/pre-push-hook.sh .git/hooks/pre-push

REPO_ROOT=$(git rev-parse --show-toplevel)

echo "check_midi: validating MIDI library before push..."
python3 "$REPO_ROOT/tools/check_midi.py" --strict
STATUS=$?

if [ $STATUS -ne 0 ]; then
    echo ""
    echo "  Push blocked: fix the errors above, then push again."
    echo "  Run 'python3 tools/check_midi.py' for a full library report."
fi

exit $STATUS
