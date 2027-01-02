#!/usr/bin/env python3
# checks that the front end does not compare the sizes in bytes of two types:
# 'int' and 'i32' are both 4 bytes on rv32i and differ on x86_64, so such a
# comparison makes the rules depend on the target; the rules compare
# 'type::check_width_bytes'. the backend ('machine*.hpp', 'assembler*.hpp')
# works with sizes and is not checked
# note: a side is a call of 'size_bytes()' or a local initialized with one, a
#       size that reaches the comparison another way is not seen
# usage: qa/lint/check-widths.py [src directory]
# exits 1 and prints each comparison when there is one
import glob
import os
import re
import sys

SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..',
                   'src')

# the comparisons that mean the size, as (file, text)
ALLOWED = {
    # 'toc::is_wider_than_target': does the target have a type of this size
    ('toc.hpp', 'tp.size_bytes() > widest.size_bytes()'),
}

# a comment, or a string or character literal, which may hold '//'
SKIPPED = re.compile(
    r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|(?<!\w)\'(?:\\.|[^\'\\\n])+\'',
    re.S)

# the '(b.size())' of 'at(b.size())' or the '[i]' of 'a[i]', with one level of
# calls inside
ARGUMENTS = r'(?:\((?:[^()]|\([^()]*\))*\)|\[[^][]*\])'

# e.g. 'dst.type_ref().size_bytes()'
CALL = rf'(?:\w+{ARGUMENTS}?\s*(?:\.|->)\s*)+size_bytes\(\)'

# e.g. 'const size_t type_size_bytes{get_type().size_bytes()};'
LOCAL = re.compile(r'\bsize_t\s+(\w+)\{\s*' + CALL + r'\s*\}')

OPERATOR = r'\s*(?:<=>|[=!<>]=|<(?!<)|>(?!>))\s*'


def without_comments(src):
    # blanks keep the line numbers
    return SKIPPED.sub(lambda m: re.sub(r'[^\n]', ' ', m.group()), src)


def comparisons(src):
    # the (line, text) of each comparison of two sizes
    src = without_comments(src)
    names = sorted(set(LOCAL.findall(src)))
    side = '(?:' + '|'.join([CALL] + [rf'\b{n}\b(?!\s*[.(])'
                                      for n in names]) + ')'

    for match in re.finditer(side + OPERATOR + side, src):
        line = src.count('\n', 0, match.start()) + 1
        yield line, ' '.join(match.group().split())


def main():
    directory = sys.argv[1] if len(sys.argv) > 1 else SRC

    if not os.path.isdir(directory):
        sys.exit(f"'{directory}' is not a directory")

    unused = set(ALLOWED)
    problems = []

    for path in sorted(glob.glob(os.path.join(directory, '*.[hc]pp'))):
        base = os.path.basename(path)

        if base.startswith(('machine', 'assembler')):
            continue

        with open(path) as file:
            src = file.read()

        for line, text in comparisons(src):
            if (base, text) in ALLOWED:
                unused.discard((base, text))
                continue

            problems.append(f"src/{base}:{line}: '{text}' compares sizes, "
                            "use 'check_width_bytes()'")

    for base, text in sorted(unused):
        problems.append(f"src/{base}: '{text}' is allowed by "
                        'check-widths.py and not there')

    for problem in problems:
        print(problem)

    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
