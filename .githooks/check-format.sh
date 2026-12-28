#!/bin/sh
# Usage: check-format.sh <base> <head>
# Fails if lines changed between <base> and <head> don't match .clang-format.
# Shared by the pre-push hook and the format CI workflow.
base=$1
head=$2

out=$(git clang-format --diff \
    --extensions c,cc,cpp,cxx,h,hpp,ixx,cppm \
    "$base" "$head" -- . ':!Vortex-Engine/vendor')

case "$out" in
    "" | *"no modified files to format"* | *"did not modify any files"*)
        exit 0 ;;
esac

echo "$out"
echo
echo "Unformatted code. To fix the changed lines, run:"
echo "    git clang-format $base"
exit 1
