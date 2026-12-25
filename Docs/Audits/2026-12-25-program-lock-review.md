# Third adversarial review of the program lock (#6703 c9), 2026-12-25

Verdict: **passes** for the lock as built in a trial compiler of 00:59
(sha256 cbb021438f87) from the sources this review is committed beside. They
stood on an older base there, & the reviewer has not seen the later one built.
Question: could injected code in a locked program still do what its effects
forbid? Reviewer: review3. Injected code is stood in for by ptrace register
substitution on a locked build; x86-64 Linux 6.18 & 7.2.

## The first round did not pass
On the lock's first version a program that only prints could `kill` & `tgkill`
any process of its user (a sleep beside it ended, status 137).

## Now
Refused with R0817, the other process untouched, in a printing program & a
reading one: kill (another pid, group 0, -1, -pid, high bits), tgkill, tkill,
rt_sigqueueinfo, pidfd_send_signal, prlimit64, setpriority,
sched_setaffinity, setpgid, fcntl F_SETOWN/F_SETOWN_EX/F_SETSIG, ioctl
FIOSETOWN/SIOCSPGRP/TIOCSIG. Signal 0 stays free, as the spec says. A program
that calls core.sys.kill & setpriority still ends its target.
File changes: lsp's attacks (66 refused, the rest reading or terminal size),
including my earlier nine; the first round's ptrace file attacks were run on
that version (openat, unlink, truncate, chmod refused; succeed with the lock
off). Ordinary file, log, terminal-line, task, socket & held-folder programs
work at O1; held folders answer the same with the lock off.

## Limits the spec states
No paths; reading open; inherited open files; Net's socket files & asking
other programs; Exec & FFI unlocked; sys.kill/setpriority reach every process
of the user; a write right reaches the kernel's own files (cgroup.kill).

## Not judged
The quiet start-up timing; cases needing jetpack & the C pack; ioctl TIOCSPGRP
& TIOCSWINSZ on a real terminal (still allowed by type); the mended compiler
at O0 & --release with my own probes (lsp runs its attacks at O0, O1, O2);
an older public claim. The builder searched for one afterwards: the spec, the environment page
& the texts of R0817 & R0818 claim nothing beyond the limits above. The spec
now names the two terminal requests as a limit too.
