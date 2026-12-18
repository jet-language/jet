# Prints the body of the first ```<fence> block in the "Native Library
# embedding" section of a Markdown page (`awk -v fence=c -f fence.awk page.md`).
/^## / { section = ($0 == "## Native Library embedding") }
inside && $0 == "```" { inside = 0; done = 1; next }
inside { print; next }
section && !done && $0 == ("```" fence) { inside = 1 }
