# osqa emulator

Emulates the FPGA program.

## usage

`./make.sh` to build the emulator

`./osqa ../prog-rv32i-fpga.bin sdcard.img` to run an image that
`baz --target=rv32i-fpga` wrote, with an SD card image, which must exist,
e.g. made with `truncate -s 8M sdcard.img`;
`../run-rv32i-fpga.sh` does the same with a temporary card, or with the one
given as its second argument.

The emulator exits with the exit code of the program. `CPU error: N` is an
access or an instruction the soft core does not run, e.g. 1305 is a
'sector_read' and 1304 a 'sector_write' past the end of the card image and 1301
a write past the 8 MB of memory, e.g. to the stack of an image compiled with a
larger '--memory'; it then exits with N modulo 256.

## todo

```
[ ] record the maximum used stack space during a run
[ ] building the immediate values can be done with 1 AND, 1 SHIFT per section
    using a hardcoded mask instead of current 3 SHIFT, 1 AND, 2 ADD, 1 SUB
[ ] in debug mode print the values of used registers, immediate values and result
```
