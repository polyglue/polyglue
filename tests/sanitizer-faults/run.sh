#!/bin/sh
# Compile one seeded fault with the given sanitizer and require the sanitizer's report and a failure exit.
set -u
source="$1"
sanitizer="$2"
report="$3"
work="$4"
compiler=clang

case "$source" in
    *.cpp) compiler=clang++ ;;
esac

"$compiler" -g -O0 -fsanitize="$sanitizer" -fno-sanitize-recover=all -fno-omit-frame-pointer "$source" -o "$work/fault" -lpthread || exit 1

if "$work/fault" > "$work/fault.log" 2>&1; then
    echo "Seeded fault $source passed under $sanitizer"
    exit 1
fi

if ! grep -q "$report" "$work/fault.log"; then
    cat "$work/fault.log"
    echo "Seeded fault $source failed without the $report report"
    exit 1
fi

echo "Seeded fault $source detected by $sanitizer"
