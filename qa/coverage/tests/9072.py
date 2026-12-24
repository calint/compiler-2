#!/usr/bin/python3
# reads the output only when the pipe is full and the program had the time to
# end; it writes two bytes more than the pipe holds

import array
import fcntl
import os
import subprocess
import sys
import termios
import time

pipe_bytes = 4096

# the command of the target, from the runner
command = os.environ['PROGRAM_COMMAND_LINES'].splitlines()
reader, writer = os.pipe()
fcntl.fcntl(writer, fcntl.F_SETPIPE_SZ, pipe_bytes)
p = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=writer)
os.close(writer)

waiting = array.array('i', [0])
deadline = time.monotonic() + 5
while waiting[0] < pipe_bytes and time.monotonic() < deadline:
    time.sleep(0.01)
    fcntl.ioctl(reader, termios.FIONREAD, waiting)
# a program that does not wait for its last bytes ends now
time.sleep(0.2)

with os.fdopen(reader, 'rb') as output:
    text = output.read()
print(len(text), text[pipe_bytes:].decode())
# a program judged by its output exits 0, see 'cases.sh'
sys.exit(p.wait())
