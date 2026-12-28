set -eu
jet=$1
# Own a fresh build folder. Allow the ordinary build to rewrite its
# records and publish its executable elsewhere, but deny new children.
mkdir .jet
mkdir .jet/build
mkdir .jet/build/receipts .jet/build/options
for name in receipt options times; do
    : >".jet/build/$name.json"
done
folder="$(pwd -P)/.jet/build/step-traces"
trap 'chmod u+w .jet/build' EXIT
chmod u-w .jet/build
{
    echo before >&2
    "$jet" build --trace-file denied.json --output-dir denied main.jet
    echo after >&2
} 2>denied.err
test ! -e "$folder"
warning="jet: the build's trace can't take its steps' processes: couldn't create \`$folder\`"
error="permission denied during write \`$folder\`: Permission denied (os error 13)"
printf '%s\n' before "$warning: $error" after >expected.err
cmp expected.err denied.err
denied/app

chmod u+w .jet/build
"$jet" build --trace-file allowed.json --output-dir allowed main.jet
allowed/app
