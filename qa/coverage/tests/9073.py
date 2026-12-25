#!/usr/bin/python3
# the input is a pipe that has ended and the output is read only when its pipe
# is full, which holds less than the program writes; 'run-rv32i-qemu.sh' keeps
# the input open for qemu, which else drops what waits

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
if os.environ['MACHINE'] == 'rv32i-qemu':
    image = command[-1]
    command = ['../../../run-rv32i-qemu.sh', image]

ended_input, input_writer = os.pipe()
os.close(input_writer)
reader, writer = os.pipe()
fcntl.fcntl(writer, fcntl.F_SETPIPE_SZ, pipe_bytes)
p = subprocess.Popen(command, stdin=ended_input, stdout=writer)
os.close(ended_input)
os.close(writer)

waiting = array.array('i', [0])
deadline = time.monotonic() + 5
while waiting[0] < pipe_bytes and time.monotonic() < deadline:
    time.sleep(0.01)
    fcntl.ioctl(reader, termios.FIONREAD, waiting)
# a program whose output is dropped goes on now
time.sleep(0.2)

with os.fdopen(reader, 'rb') as output:
    text = output.read()
print(len(text), text[-2:].decode())
# a program judged by its output exits 0, see 'cases.sh'
sys.exit(p.wait())
