# Writes a stand-in board programmer: a shell script at <path> that leaves
# a `ran` file beside itself and exits with <status>.
#
#   python3 programmer.py <path> <status>
import os, sys

path, status = sys.argv[1], int(sys.argv[2])
os.makedirs(os.path.dirname(path), exist_ok=True)
with open(path, "w") as f:
    f.write('#!/bin/sh\ntouch "$(dirname "$0")/ran"\nexit %d\n' % status)
os.chmod(path, 0o755)
