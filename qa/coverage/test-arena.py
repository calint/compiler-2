#!/usr/bin/env python3
# Run from any directory with: qa/coverage/test-arena.py
# Requires an already-built baz compiler, nasm, and ld.
# Tests two things: reported variable usage and actual ELF/runtime layout.
import os
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
# Shared Baz helpers. A failed assertion exits with its numbered error code.
# item occupies 16 bytes: one i8 tag, 3 bytes of padding and three i32 values.
COMMON = """func assert(err, condition bool) { if not condition exit(err) }
type item { tag i8, values i32[3] }
func bump(value mut item) { value.values[2] = value.values[2] + 1 }
"""
# Runtime checks: the first local is zeroed; sibling blocks re-zero storage;
# nested indexing and mutation through a function argument work without
# corrupting neighbors. Placement is checked from the compiler's comments.
BODY = """    var first_local = i8[3]
    assert(2, first_local[0] == 0)
    first_local[2] = 23
    {
        var temporary = i8[5]
        temporary[0] = 99
    }
    {
        var temporary = i8[5]
        assert(4, temporary[0] == 0)
    }
    var items = item[2]
    var index = 1
    items[index].tag = 9
    items[index].values[2] = 41
    bump(items[index])
    assert(5, items[index].values[2] == 42)
    assert(6, items[index].tag == 9)
    assert(7, first_local[2] == 23)
"""


def elf_layout(path):
    # Decode ELF64 directly so the test does not depend on readelf's text format.
    # '<' means little-endian; H/I/Q are 16/32/64-bit unsigned fields.
    image = path.read_bytes()
    header = struct.unpack_from("<16sHHIQQQIHHHHHH", image)
    # ELF magic, 64-bit class (2), little-endian encoding (1).
    assert header[0][:6] == b"\x7fELF\x02\x01"
    # Header indices: [6] section-table offset, [11] section-entry size,
    # [12] section count, [13] index of the section-name string table.
    # Each section tuple is (name offset, type, flags, address, file offset,
    # size, link, info, alignment, entry size).
    sections = [
        struct.unpack_from("<IIQQQQIIQQ", image, header[6] + index * header[11])
        for index in range(header[12])
    ]
    names_section = sections[header[13]]
    names = image[names_section[4]:names_section[4] + names_section[5]]
    # Section names are null-terminated strings; section[0] indexes that table.
    by_name = {
        names[section[0]:].split(b"\0", 1)[0].decode(): section
        for section in sections
    }
    # Header indices: [5] program-header offset, [9] entry size, [10] count.
    # Each segment tuple is (type, flags, file offset, virtual address,
    # physical address, file size, memory size, alignment).
    segments = [
        struct.unpack_from("<IIQQQQQQ", image, header[5] + index * header[9])
        for index in range(header[10])
    ]
    # PT_LOAD (1) with read/write flags (4 | 2): data and vars share one segment.
    writable = [segment for segment in segments if segment[0] == 1 and segment[1] == 6]
    assert len(writable) == 1
    return by_name, writable[0]


def placement_offsets(assembly):
    # Declarations are commented as '; [main.baz:5:9] name: i8[3] (3 B @ [rbp + 16])';
    # returns each name's offsets from rbp in declaration order.
    offsets = {}
    pattern = r";\s*\[[^\]]+:\d+:\d+\] (\w+): \S+ \(\d+ B @ \[rbp(?: ([+-]) (\d+))?\]\)"
    for name, sign, offset in re.findall(pattern, assembly):
        value = int(offset or 0)
        offsets.setdefault(name, []).append(-value if sign == "-" else value)
    return offsets


def compile_source(directory, source, vars_size, options):
    # Reuse a temporary source filename. stdout is assembly; stderr is diagnostics.
    # --vars is the CLI option for the reserved variable-storage size.
    source_path = directory / "arena.baz"
    source_path.write_text(source)
    # Instrumented compiler builds leave profiles outside the temporary directory
    # so the coverage runner can collect them after this test exits.
    environment = {
        **os.environ,
        "LLVM_PROFILE_FILE": str(ROOT / "qa/coverage/arena-%p.profraw"),
    }
    result = subprocess.run(
        [str(ROOT / "baz"), str(source_path), f"--vars={vars_size}", "--reproduce-source", *options],
        cwd=directory, env=environment, text=True, capture_output=True,
    )
    return result


if not (ROOT / "baz").exists():
    sys.exit(f"'{ROOT / 'baz'}' is missing, build it with './make.sh -O3 build'")

# Generated source, assembly, objects, and executables are deleted on exit.
with tempfile.TemporaryDirectory(prefix="baz-arena-") as temporary:
    directory = Path(temporary)
    # Each layout is (global data source, extra runtime assertions, data bytes,
    # expected data offsets from the label 'dat').
    # Ten bytes, including three padding bytes that align 'second', need six
    # bytes of alignment padding before vars; sixteen need none.
    layouts = {
        "no-data": ("", "", 0, {}),
        "odd-data": (
            "dat first = i8(7)\ndat second = i32(123456)\ndat third = i8[2]{11, 22}\n",
            """    assert(12, first == 7)
    assert(13, second == 123456)
    assert(14, third[1] == 22)
""", 10, {"first": 0, "second": 4, "third": 8}),
        "aligned-data": (
            "dat first = i64[2]{7, 9}\n",
            """    assert(10, first[0] == 7)
    assert(11, first[1] == 9)
""", 16, {"first": 0}),
    }
    # Exercise bounds checks, no runtime checks, and
    # disabled assembly optimization. All must agree on storage requirements.
    modes = {
        "checked": ["--checks=upper,lower,line"],
        "production": [],
        "unoptimized": ["--checks=upper,lower,line", "--nopt"],
    }
    # 1. Check only the 'max body vars size' statistic of the report after the code.
    # Vary the data prefix around alignment boundaries: neither data bytes nor
    # the padding before vars may contribute to the reported variable peak.
    # The inferred array also checks a data size learned from its initializer.
    statistics_layouts = [
        ("no-data", ""),
        ("odd-data", layouts["odd-data"][0]),
        ("aligned-data", layouts["aligned-data"][0]),
        ("one-byte", "dat data = i8[1]\n"),
        ("before-alignment", "dat data = i8[15]\n"),
        ("after-alignment", "dat data = i8[17]\n"),
        ("before-second-alignment", "dat data = i8[31]\n"),
        ("second-alignment", "dat data = i8[32]\n"),
        ("inferred-data", "dat data = i8[]{" + ", ".join(["1"] * 17) + "}\n"),
    ]
    # Each case is (name, declarations before main, main body, expected peak bytes).
    # These are simultaneous storage requirements, not sums of all declarations.
    statistics_cases = [
        ("no-vars", "", "", 0),
        ("local", "", "var local = i8[3]", 3),
        # Sibling blocks do not coexist: 3 + max(5, 2) = 8.
        ("sibling-scopes", "",
         "var local = i8[3]{}\n{ var temporary = i8[5] }\n"
         "{ var temporary = i8[2] }", 8),
        # Nested blocks coexist: 3 + 5 + 7 = 15; the later 4-byte block reuses space.
        ("nested-scopes", "",
         "var local = i8[3]{}\n{ var outer = i8[5]{}\n"
         "{ var inner = i8[7] } }\n{ var reused = i8[4] }", 15),
        # Global vars remain live while main runs: 11 + 3 + 5 = 19.
        ("global-and-local", "var global = i8[11]\n",
         "var local = i8[3]{}\n{ var temporary = i8[5] }", 19),
        # main, middle, and leaf need 3 + 5 + 7 = 15 together.
        # Calling middle again must reuse its storage, not accumulate another 12.
        ("nested-calls",
         "func leaf() { var leaf_local = i8[7] }\n"
         "func middle() { var middle_local = i8[5] leaf() }\n",
         "var local = i8[3]\nmiddle()\nmiddle()", 15),
        # Two aligned records: 2 * (1 + 3 padding + 3 * 4) = 32.
        ("structured-array", "type record { tag i8, values i32[3] }\n",
         "var records = record[2]", 32),
    ]
    for name, data_source in statistics_layouts:
        for case, declarations, body, expected_size in statistics_cases:
            # Parsing an unused function must not inflate generated-program usage.
            source = (data_source + declarations
                      + "func unused() { var unused_local = i8[1024] }\n"
                      + "func main() {\n" + body + "\n}\n")
            for mode, options in modes.items():
                result = compile_source(directory, source, 4096, options)
                context = (name, case, mode)
                assert result.returncode == 0, (context, result.stderr)
                # Statistics are NASM comments such as '; max body vars size: 15 B'.
                # Ignore alignment whitespace and other comment labels.
                statistics = {}
                for line in result.stdout.splitlines():
                    if line.startswith(";") and ":" in line:
                        label, value = line[1:].split(":", 1)
                        statistics[label.strip()] = value.strip()
                assert statistics["max body vars size"] == f"{expected_size} B", (context, statistics)
            print(f"arena {name} {case} max body vars size: ok", flush=True)

    for count in (16, 17):
        source = f"func main() {{ var buffer = i8[{count}] }}\n"
        result = compile_source(directory, source, 16, [])
        assert result.returncode == (0 if count == 16 else 1), result.stderr
        if count == 17:
            assert "variable 'buffer' does not fit in the variable storage" in result.stderr, result.stderr
        print(f"arena capacity {count}: ok", flush=True)

    # 2. Assemble, link, and execute programs, then inspect their ELF layout.
    for name, (data_source, checks, data_size, data_offsets) in layouts.items():
        source = data_source + COMMON + "func main() {\n" + BODY + checks + "}\n"
        for mode, options in modes.items():
            measurements = []
            # Compare 4 KiB and 1 MiB reservations: only memory size should grow.
            for vars_size in (4096, 1048576):
                result = compile_source(directory, source, vars_size, options)
                assert result.returncode == 0, result.stderr
                offsets = placement_offsets(result.stdout)
                # rbp points at vars, which start at the data end rounded up
                # to 16 bytes, so the data is below rbp
                vars_start = (data_size + 15) // 16 * 16
                assert offsets["first_local"] == [0], offsets
                # sibling blocks reuse the same storage
                assert len(set(offsets["temporary"])) == 1, offsets
                for data_name, data_offset in data_offsets.items():
                    assert offsets[data_name] == [data_offset - vars_start], offsets
                assembly = directory / "arena.s"
                assembly.write_text(result.stdout)
                subprocess.run(["nasm", "-Werror", "-f", "elf64", "arena.s"], cwd=directory, check=True)
                subprocess.run(
                    ["ld", "-s", "-T", str(ROOT / "baz.ld"), "-o", "arena", "arena.o"],
                    cwd=directory, check=True,
                )
                executable = directory / "arena"
                run = subprocess.run([str(executable)], capture_output=True)
                # Nonzero exit codes identify the failed Baz assertion in BODY/checks.
                assert run.returncode == 0, (name, mode, run.returncode, run.stderr)
                sections, segment = elf_layout(executable)
                variables = sections[".bss.vars"]
                # SHT_NOBITS (8) reserves memory without storing bytes in the file.
                # SHF_WRITE | SHF_ALLOC (1 | 2) makes it writable allocated storage.
                assert variables[1] == 8 and variables[2] & 3 == 3
                assert variables[5] == vars_size
                assert variables[3] % 16 == 0
                if data_size:
                    data = sections[".data"]
                    assert data[5] == data_size
                    # Round the exclusive data-end address up to a multiple of 16.
                    assert variables[3] == (data[3] + data_size + 15) // 16 * 16
                else:
                    # With no initialized data, vars starts at the RW segment base.
                    assert variables[3] == segment[3]
                # The file backs only initialized data; memory must cover vars too.
                assert segment[5] == data_size
                assert segment[6] >= variables[3] - segment[3] + vars_size
                # Startup uses rbp for the arena base, not the OS-provided rsp.
                assert "default rel" in result.stdout
                assert "mov rbp, strict qword vars" in result.stdout
                assert "mov rsp," not in result.stdout
                # (whole file bytes, RW segment file bytes, RW segment memory bytes)
                measurements.append((executable.stat().st_size, segment[5], segment[6]))
            # Neither file size may grow with the reservation; memory grows exactly
            # by the requested difference, without a hidden file-backed padding gap.
            assert measurements[0][:2] == measurements[1][:2], measurements
            assert measurements[1][2] - measurements[0][2] == 1048576 - 4096
            print(f"arena {name} {mode}: ok", flush=True)

    # byte fields keep the unaligned boundary offsets such as 2047
    for offset in (2047, 2048, 8196, 2147483647, 2147483648, 2147483656):
        source = f"""type large {{ padding i8[{offset}], value i8, next i8 }}
func noinline update(value mut i8) {{ value = value + 1 }}
func main() {{
    var data = large
    data.value = 7
    data.next = data.value
    var equal = data.value == data.next
    data.value = -data.value
    update(data.next)
}}
"""
        for mode, options in modes.items():
            result = compile_source(directory, source, (offset + 4111) // 16 * 16, options)
            assert result.returncode == 0, (offset, mode, result.stderr)
            assert f"[rbp + {offset}]" in result.stdout if offset <= 2147483647 else f", {offset}\n" in result.stdout
            assembly = directory / "large.s"
            assembly.write_text(result.stdout)
            subprocess.run(["nasm", "-Werror", "-f", "elf64", str(assembly)], check=True)
        print(f"arena large offset {offset}: ok", flush=True)

    for offset in (2147483647, 2147483648, 2147483656):
        source = COMMON + f"""type large {{ padding i8[{offset}], value i32, next i32, equal bool, values i32[3] }}
func noinline update(value mut i32) {{ value = value + 1 }}
func noinline probe(data mut large) {{
    data.value = 7
    data.next = data.value
    data.equal = data.value == data.next
    assert(20, data.equal)
    data.next = 8
    data.equal = data.value == data.next
    assert(21, not data.equal)
    data.value = -data.value
    assert(22, data.value == -7)
    update(data.next)
    assert(23, data.next == 9)
    var index = 2
    data.values[index] = 42
    assert(24, data.values[index] == 42)
}}
func main() {{
    var data = large
    probe(data)
}}
"""
        harness = f"""
section .text
    global probe_entry
probe_entry:
    lea rbp, [probe_frame]
    mov rbx, rbp
    lea rax, [probe_values]
    mov rdx, {offset}
    sub rax, rdx
    mov [rbx], rax
    call func.probe
    mov eax, 60
    xor edi, edi
    syscall
section .data
align 16
probe_frame: times 4096 db 0
probe_values: times 32 db 0
"""
        for mode, options in modes.items():
            result = compile_source(directory, source, (offset + 4111) // 16 * 16, options)
            assert result.returncode == 0, (offset, mode, result.stderr)
            assembly = directory / "probe.s"
            # with '--checks=line' a failed check jumps to the label of its
            # line, which sets the line and reports it
            line_label = re.search(r"^(baz_bounds_line_(\d+)):", result.stdout, re.MULTILINE)
            assert line_label or mode == "production", (offset, mode)
            panic_harness = f"""
section .text
global panic_entry
panic_entry:
    jmp {line_label.group(1)}
""" if mode != "production" else ""
            assembly.write_text(result.stdout + harness + panic_harness)
            subprocess.run(["nasm", "-Werror", "-f", "elf64", "probe.s"], cwd=directory, check=True)
            subprocess.run(
                ["ld", "-e", "probe_entry", "-T", str(ROOT / "baz.ld"), "-o", "probe", "probe.o"],
                cwd=directory, check=True,
            )
            run = subprocess.run([str(directory / "probe")], capture_output=True)
            assert run.returncode == 0, (offset, mode, run.returncode, run.stderr)
            if panic_harness:
                subprocess.run(
                    ["ld", "-e", "panic_entry", "-T", str(ROOT / "baz.ld"), "-o", "panic", "probe.o"],
                    cwd=directory, check=True,
                )
                run = subprocess.run([str(directory / "panic")], capture_output=True)
                assert run.returncode == 255, (offset, mode, run.returncode, run.stderr)
                expected = f"arena.baz:{line_label.group(2)}\n".encode()
                assert run.stderr.startswith(b"\npanic: bounds at "), run.stderr
                assert run.stderr.endswith(expected), run.stderr
        print(f"arena large offset runtime {offset}: ok", flush=True)

    source = COMMON + """func noinline update(value mut i32) { value = value + 1 }
func main() {
    var value = i32(41)
    update(value)
    assert(1, value == 42)
}
"""
    for vars_size in (2147483648, 4294967296):
        for options in (["--checks=frame"], ["--checks=upper,lower,line,frame", "--nopt"]):
            result = compile_source(directory, source, vars_size, options)
            assert result.returncode == 0, (vars_size, options, result.stderr)
            assembly = directory / "frame.s"
            assembly.write_text(result.stdout)
            subprocess.run(["nasm", "-Werror", "-f", "elf64", "frame.s"], cwd=directory, check=True)
            subprocess.run(
                ["ld", "-T", str(ROOT / "baz.ld"), "-o", "frame", "frame.o"],
                cwd=directory, check=True,
            )
            run = subprocess.run([str(directory / "frame")], capture_output=True)
            assert run.returncode == 0, (vars_size, options, run.returncode, run.stderr)
        print(f"arena large frame capacity {vars_size}: ok", flush=True)

    # dats of 2 GiB put 'vars' beyond the reach of an address relative to the
    # code, and 'low' below the base beyond a 32-bit displacement
    source = COMMON + """dat low = i32[4]{1, 2, 3, 4}
dat gap = i8[2147483648]
dat high = i8[2]{5, 6}
func noinline sum(values i32[], count) total {
    total = 0
    var index = 0
    loop {
        if index == count break
        total = total + values[index]
        index = index + 1
    }
}
func main() {
    var index = 3
    assert(1, low[index] == 4)
    low[index] = 40
    assert(2, sum(low, 4) == 46)
    var copy = i32[4]
    array_copy(low, copy, 4)
    assert(3, arrays_equal(copy, low, 4))
    assert(4, high[1] == 6)
    assert(5, gap[2147483647] == 0)
}
"""
    for options in ([], ["--checks=noub"], ["--checks=noub", "--nopt"]):
        result = compile_source(directory, source, 4096, options)
        assert result.returncode == 0, (options, result.stderr)
        # note: nasm writes the zeros of a 'resb' at once, those of a 'times'
        #       one by one, which takes minutes
        assembly = directory / "gap.s"
        assembly.write_text(re.sub(r"^times (\d+) db 0$", r"resb \1", result.stdout, flags=re.MULTILINE))
        subprocess.run(["nasm", "-Werror", "-w-zeroing", "-f", "elf64", "gap.s"], cwd=directory, check=True)
        subprocess.run(["ld", "-s", "-T", str(ROOT / "baz.ld"), "-o", "gap", "gap.o"], cwd=directory, check=True)
        (directory / "gap.o").unlink()
        run = subprocess.run([str(directory / "gap")], capture_output=True)
        (directory / "gap").unlink()
        assert run.returncode == 0, (options, run.returncode, run.stderr)
    print("arena dats beyond 2 GiB: ok", flush=True)

    for declaration in (
        "type huge { values i64[2305843009213693952] }",
        "type huge { values i8[9223372036854775807], extra i8 }",
        "var huge = i64[2305843009213693952]",
        "dat huge = i64[2305843009213693952]",
        "dat huge = i64[1152921504606846976]",
    ):
        result = compile_source(directory, declaration + "\nfunc main() {}\n", 4096, [])
        assert result.returncode == 1, result.stderr
        assert "storage size exceeds signed 64-bit range" in result.stderr, result.stderr
    print("arena storage arithmetic overflow: ok", flush=True)