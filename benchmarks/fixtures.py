"""Generated RFC 0002 sources and independent expected work counts."""
from dataclasses import dataclass
import re

WORKLOADS = ("lookup", "nested", "repeated", "expression", "functions", "modules")
SIZES = (10, 100, 1000, 10000)


@dataclass(frozen=True)
class Fixture:
    sources: tuple
    nodes: int
    references: int
    cross_file: int = 0

    @property
    def tokens(self):
        # Generator subset has only words and single-character punctuation.
        return sum(len(re.findall(rb"\w+|[^\s\w]", data)) for data in self.sources)


def generate(workload, n):
    """Count every function and local, including the enclosing function."""
    if n not in (*SIZES, 100000) or workload not in WORKLOADS:
        raise ValueError("unknown benchmark case")
    m = n - 1
    if workload in ("functions", "modules"):
        count = n if workload == "functions" else m
        library = "".join(f"int32 f{i:06}(){{return 1;}}\n" for i in range(count)).encode()
        if workload == "functions":
            return Fixture((library,), 4*n + 1, 0)
        call = f"Math.f{m-1:06}();\n"
        app = ("void run(){\n" + call*m + "}\n").encode()
        return Fixture((library, app), 8*m + 4, 2*m, 2*m)

    lines = ["void run(){"]
    nodes, refs = 3, 0  # source, function, body
    if workload == "lookup":
        lines.append("int32 x000000=1;")
        lines.extend(f"int32 x{i:06}=x000000;" for i in range(1, m))
        nodes += 2*m
        refs = m-1
    elif workload == "nested":
        for start in range(0, m, 16):
            depth = min(16, m-start)
            for i in range(depth):
                value = "1" if i == 0 else "x0"
                lines.append(f"{{int32 x{i}={value};")
            lines.append("}"*depth)
            refs += depth-1
        nodes += 3*m
    elif workload == "repeated":
        lines.append("int32 x=1;")
        lines.extend(["{int32 y=x+x+x+x+x+x+x+x;}"] * (m-1))
        nodes += 2 + 17*(m-1)
        refs = 8*(m-1)
    else:
        lines.extend(["{int32 y=1;}"] * (m-1))
        lines.append("int32 x=" + "+".join(["1"]*n) + ";")
        nodes += 3*(m-1) + 2*n
    lines.append("}")
    return Fixture((("\n".join(lines)+"\n").encode(),), nodes, refs)
