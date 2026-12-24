"""Makes every load restartable by the cartridge window's abort handler (source/ds/rom.c).

A real ARM9 leaves the base register alone when a load aborts. melonDS 1.1 does not if the load also writes that
register. So in front of each such load this copies the register about to be lost to r9, which the compiler is told
not to use (-ffixed-r9). The handler applies the same rule to know when to look there.
melonDS also performs the register write after switching to abort mode, where lr holds the return address. So nothing
is loaded into lr directly, and lr is never stepped by a load: those go through r9 or separate instructions.
The added instructions can push a constant out of reach of its load; those few loads get the address in two steps.
usage: keep_base.py <in.s> <out.s> <out.o> <assembler command...>"""
import re, subprocess, sys

COND = "eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le"
LOAD = re.compile(r"^\tldr(sb|sh|b|h|d)?(%s)?\t(\w+), (?:(\w+), )?\[(\w+)(?:, ([^\]]*))?\](!)?(?:, (.+))?$" % COND)
MANY = re.compile(r"^\tldm(?:ia|ib|da|db|fd)?(%s)?\t(\w+)(!)?, \{(.*)\}$" % COND)
NUMBER = {"sl": 10, "fp": 11, "ip": 12, "sp": 13, "lr": 14, "pc": 15, **{"r%d" % i: i for i in range(16)}}


def register(text):
    m = re.match(r"^-?(\w+)", text or "")
    return NUMBER.get(m[1]) if m else None


def members(text):
    out = set()
    for part in text.replace(" ", "").split(","):
        a, _, b = part.partition("-")
        out |= set(range(NUMBER[a], NUMBER[b or a] + 1))
    return out


NAME = {v: k for k, v in NUMBER.items()}


def step(cond, base, amount):
    sign, amount = ("sub", amount[1:]) if amount[0] == "-" else ("sub", "#" + amount[2:]) if amount[:2] == "#-" else ("add", amount)
    return "\t%s%s\t%s, %s, %s" % (sign, cond, base, base, amount)


def avoid_lr(text):
    """Rewrites a load that would write lr; returns None if it is fine as it is."""
    load, many = LOAD.match(text), MANY.match(text)
    if load:
        size, cond, rd, _, rn, inside, back, after = load.groups()
        cond = cond or ""
        if NUMBER[rn] in (13, 15) or not (NUMBER[rd] == 14 or NUMBER[rn] == 14 and (back or after)): return None
        out = ["\tldr%s%s\t%s, [%s%s]" % (size or "", cond, "r9" if NUMBER[rd] == 14 else rd, rn, ", " + inside if inside else "")]
        if size == "d" or after and NUMBER[rd] == register(after): sys.exit("not handled: " + text)
        if back or after: out.append(step(cond, rn, after or inside))
        if NUMBER[rd] == 14: out.append("\tmov%s\tlr, r9" % cond)
        return out
    if many:
        cond, rn, back, regs = many.groups()
        base, regs, cond = NUMBER[rn], sorted(members(regs)), cond or ""
        if base == 13 or not (14 in regs or base == 14 and back): return None
        if 15 in regs: sys.exit("not handled: " + text)
        mode = re.match(r"^\tldm(ia|ib|da|db|fd)?", text)[1]
        first = {"ib": 4, "da": 4 - 4 * len(regs), "db": -4 * len(regs)}.get(mode, 0)
        order = [r for r in regs if r != base] + [r for r in regs if r == base]     # the base goes last
        out = []
        for r in order:
            if r == 14: out += ["\tldr%s\tr9, [%s, #%d]" % (cond, rn, first + 4 * regs.index(r)), "\tmov%s\tlr, r9" % cond]
            else: out.append("\tldr%s\t%s, [%s, #%d]" % (cond, NAME[r], rn, first + 4 * regs.index(r)))
        if back: out.append(step(cond, rn, "#%d" % ((-4 if mode in ("da", "db") else 4) * len(regs))))
        return out
    return None


count = rewritten = 0
with open(sys.argv[1]) as source, open(sys.argv[2], "w", newline="\n") as target:
    def lines():
        global rewritten
        for number, line in enumerate(source, 1):
            other = avoid_lr(line.split("@")[0].rstrip())
            if other is None: yield number, line
            else:
                rewritten += 1
                for text in other: yield number, text + "\n"

    for number, line in lines():
        text = line.split("@")[0].rstrip()
        load, many = LOAD.match(text), MANY.match(text)
        keep = cond = None
        if load:
            size, cond, rd, _, rn, inside, back, after = load.groups()
            base, index = NUMBER[rn], register(inside or after)
            written = {NUMBER[rd]} | ({NUMBER[rd] + 1} if size == "d" else set())
            if base not in (13, 15):
                lost = {r for r in (base, index) if r is not None and (r in written or r == base and (back or after))}
                if len(lost) > 1: sys.exit("%s:%d: needs two registers kept: %s" % (sys.argv[1], number, text))
                if lost: keep = lost.pop()
        elif many:
            cond, rn, back, regs = many.groups()
            if NUMBER[rn] != 13 and (back or NUMBER[rn] in members(regs)): keep = NUMBER[rn]
        elif re.match(r"^\tldr(?!ex)|^\tldm", text) and "=" not in text and ".L" not in text and "[" in text:
            sys.exit("%s:%d: load not understood: %s" % (sys.argv[1], number, text))
        if keep is not None:
            target.write("\tmov%s\tr9, r%d\n" % (cond or "", keep)); count += 1
        target.write(line)

far = 0
for attempt in range(12):
    run = subprocess.run(sys.argv[4:] + ["-c", sys.argv[2], "-o", sys.argv[3]], capture_output=True, text=True)
    if run.returncode == 0: break
    bad = {int(n) for n in re.findall(r":(\d+): Error: bad immediate value for offset", run.stderr)}
    if not bad or run.stderr.count("Error:") != len(bad): sys.exit("\n".join(l for l in run.stderr.split("\n") if "Error" in l and "value for offset" not in l)[:1500])
    lines = open(sys.argv[2]).read().split("\n")
    for n in bad:
        m = re.match(r"^\t(ldr(?:sb|sh|b|h)?)(%s)?\t(\w+), (\.L[^@]*?)\s*(?:@.*)?$" % COND, lines[n - 1])
        if not m: sys.exit("cannot shorten: " + lines[n - 1])
        op, cond, rd, label = m.groups(); cond = cond or ""
        lines[n - 1] = "\tadr%sl\t%s, %s\n\t%s%s\t%s, [%s]" % (cond, rd, label, op, cond, rd, rd); far += 1
    open(sys.argv[2], "w", newline="\n").write("\n".join(lines))
else: sys.exit("constants still out of reach")
print("restartable loads: %d registers kept, %d around lr, %d constants moved" % (count, rewritten, far))
