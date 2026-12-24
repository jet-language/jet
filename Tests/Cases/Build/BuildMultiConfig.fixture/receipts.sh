# One line per receipt: the output, the profile it chose and its target.
sed -E 's/.*"output_path":"([^"]*)".*"profile":"([^"]*)".*"target_triple":"([^"]*)".*/\1 [\2] \3/' .jet/build/receipts/*.json | sort -u
