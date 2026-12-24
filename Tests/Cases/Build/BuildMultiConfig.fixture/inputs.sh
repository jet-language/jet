# Each input a receipt names must carry the sha256 of that very file.
sed -E 's/.*"inputs":\[([^]]*)\].*/\1/' .jet/build/receipts/*.json | grep -o '"path":"[^"]*","sha256":"[^"]*"' | sort -u | sed -E 's/"path":"([^"]*)","sha256":"([^"]*)"/\2  \1/' > inputs.sum
grep -c . inputs.sum
sha256sum --quiet -c inputs.sum && echo inputs agree
