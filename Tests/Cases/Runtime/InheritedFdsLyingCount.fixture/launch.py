import os, subprocess, sys

binary = sys.argv[1]

def set_listen_env():
    os.environ["LISTEN_PID"] = str(os.getpid())
    os.environ["LISTEN_FDS"] = "32"

proc = subprocess.run([binary], preexec_fn=set_listen_env, close_fds=True)
sys.exit(proc.returncode)
