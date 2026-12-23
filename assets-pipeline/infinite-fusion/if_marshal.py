"""A small reader for Ruby's Marshal format (version 4.8), enough for Infinite Fusion's Data/species.dat: nil, booleans, integers, floats,
symbols, strings, arrays, hashes and plain objects with instance variables. Anything else raises ValueError."""


class Obj:
    def __init__(self, cls):
        self.cls = cls
        self.ivars = {}

    def __repr__(self):
        return f"<{self.cls} {self.ivars}>"


class Sym(str):
    pass


class _R:
    def __init__(self, data):
        self.d = data
        self.p = 0
        self.syms = []
        self.objs = []

    def byte(self):
        b = self.d[self.p]
        self.p += 1
        return b

    def take(self, n):
        if n < 0 or self.p + n > len(self.d):
            raise ValueError("truncated")
        s = self.d[self.p : self.p + n]
        self.p += n
        return s

    def long(self):
        c = self.byte()
        c = c - 256 if c > 127 else c
        if c == 0:
            return 0
        if 5 <= c <= 127:
            return c - 5
        if -128 <= c <= -5:
            return c + 5
        if c > 0:
            return int.from_bytes(self.take(c) + b"\0" * (4 - c), "little")
        n = -c
        v = int.from_bytes(self.take(n), "little")
        return v - (1 << (8 * n))

    def symbol(self):
        t = self.byte()
        if t == ord(":"):
            s = Sym(self.take(self.long()).decode("utf-8", "replace"))
            self.syms.append(s)
            return s
        if t == ord(";"):
            return self.syms[self.long()]
        raise ValueError("symbol expected")

    def value(self):
        t = self.byte()
        c = chr(t)
        if c == "0":
            return None
        if c == "T":
            return True
        if c == "F":
            return False
        if c == "i":
            return self.long()
        if c == ":":
            self.p -= 1
            return self.symbol()
        if c == ";":
            return self.syms[self.long()]
        if c == "@":
            return self.objs[self.long()]
        if c == "I":
            v = self.value()
            for _ in range(self.long()):
                k = self.symbol()
                x = self.value()
                if isinstance(v, Obj):
                    v.ivars[k] = x
            return v
        if c == '"':
            s = self.take(self.long())
            self.objs.append(s)
            return s.decode("utf-8", "replace")
        if c == "f":
            s = self.take(self.long()).decode()
            v = {"inf": float("inf"), "-inf": float("-inf"), "nan": float("nan")}.get(s)
            v = float(s) if v is None else v
            self.objs.append(v)
            return v
        if c == "l":
            sign = self.byte()
            n = self.long() * 2
            v = int.from_bytes(self.take(n), "little")
            v = -v if sign == ord("-") else v
            self.objs.append(v)
            return v
        if c == "[":
            a = []
            self.objs.append(a)
            for _ in range(self.long()):
                a.append(self.value())
            return a
        if c in "{}":
            h = {}
            self.objs.append(h)
            for _ in range(self.long()):
                k = self.value()
                h[k] = self.value()
            if c == "}":
                self.value()  # the default value
            return h
        if c == "o":
            name = self.symbol()
            o = Obj(str(name))
            self.objs.append(o)
            for _ in range(self.long()):
                k = self.symbol()
                o.ivars[k] = self.value()
            return o
        raise ValueError(f"marshal type {c!r} is not supported")


def load(data):
    r = _R(bytes(data))
    if len(data) < 2 or data[0] != 4 or data[1] != 8:
        raise ValueError("not a Marshal 4.8 stream")
    r.p = 2
    return r.value()


