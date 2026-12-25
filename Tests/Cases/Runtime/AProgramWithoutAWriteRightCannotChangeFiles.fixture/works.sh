# works.sh: `reads`, which may write no file, with each kind of output and
# input a program is started with, the folder it reads through links, and a
# program that ends another.
reads=$PWD/.jet/build/reads
rm -rf kinds && mkdir kinds && cd kinds && echo prices >victim.txt
"$reads" >/dev/null && echo "to /dev/null: $?"
echo "to a pipe: $("$reads" </dev/null | head -n 1)"
"$reads" >out.txt 2>&1 && echo "to a file: $(head -n 1 out.txt)"
"$reads" >>out.txt && echo "added to a file: $(grep -c prices out.txt)"
"$reads" >&- 2>&-; echo "to nothing: $?"
mkdir -p tree/a/b && echo deep >tree/a/b/deep.txt && echo top >tree/top.txt
ln -s a/b tree/latest && ln -s .. tree/a/up && ln -s latest tree/twice
ln -s .. tree/out && ln -s "$PWD/victim.txt" tree/absolute && ln -s ../victim.txt tree/above && ln -s round tree/round
../.jet/build/linked
sleep 1000 & ../.jet/build/signals $!; wait $!; echo "the other program: $?"
