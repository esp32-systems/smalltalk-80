#!/usr/bin/env python3
# unshar.py SHAR OUTDIR
# Extract a shell archive without running it. Understands only what plain
# shar files use: mkdir / cd into directories (tracked as a path), and
# "cat << \SHAR_EOF > 'name'" or "sed 's/^X//' << \SHAR_EOF > 'name'" bodies.
# Paths are kept inside OUTDIR.
import os, re, sys

def main(shar, outdir):
    cwd = []
    lines = open(shar, encoding="latin-1").read().split("\n")
    i = 0
    count = 0
    while i < len(lines):
        line = lines[i].strip()
        m = re.match(r"^cd '?([^']+?)'?$", line)
        if m:
            d = m.group(1)
            if d == "..":
                cwd.pop()
            else:
                cwd.append(d)
            i += 1
            continue
        m = re.match(r"^(cat|sed 's/\^X//') << \\?'?(\w+)'? > '?([^']+?)'?$", line)
        if m:
            strip_x = m.group(1).startswith("sed")
            end, name = m.group(2), m.group(3)
            body = []
            i += 1
            while lines[i] != end:
                body.append(lines[i][1:] if strip_x and lines[i].startswith("X") else lines[i])
                i += 1
            path = os.path.abspath(os.path.join(outdir, *cwd, name))
            if not path.startswith(os.path.abspath(outdir) + os.sep):
                sys.exit(f"refusing path outside {outdir}: {path}")
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="latin-1") as f:
                f.write("\n".join(body) + "\n")
            count += 1
        i += 1
    print(f"{count} files")

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
