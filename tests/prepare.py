"""Check the C++Builder project and isolate the methods used by the portable tests."""
from pathlib import Path
import re


def check_form(source, instance, header):
    data = source.with_suffix(".dfm").read_bytes()
    cls = "T" + instance
    pos = data.index(b"TPF0")
    size = int.from_bytes(data[pos - 4:pos], "little")
    if size != len(data) - pos:
        raise ValueError(f"Truncated or oversized form for {source}")
    prefix = bytes([len(cls)]) + cls.encode() + bytes([len(instance)]) + instance.encode()
    if not data.startswith(prefix, pos + 4):
        raise ValueError(f"Unexpected form class or instance for {source}")

    # Event bindings in the binary form store a length-prefixed identifier (vaIdent).
    declarations = header.read_text(encoding="latin-1")
    definitions = source.read_text(encoding="latin-1")
    for event in re.finditer(rb"On[A-Z]\w+\x07", data):
        start = event.end()
        name = data[start + 1:start + 1 + data[start]].decode("ascii")
        if not name or name + "(" not in declarations or f"{cls}::{name}(" not in definitions:
            raise ValueError(f"Missing handler for {source} ({name})")


def check_project():
    project = Path("gfxtool.bpr")
    fields = dict(re.findall(r"^(\w+) = (.*)$", project.read_text(encoding="latin-1"), re.M))
    main = project.with_suffix(".cpp").read_text(encoding="latin-1")
    resource = Path(fields["RESFILES"])
    if f'USERES("{resource}")' not in main or not resource.stat().st_size:
        raise ValueError(f"Missing project resource {resource}")

    forms = re.findall(r'USEFORM\("(\w+\.cpp)", (\w+)\)', main)
    sources = [project.with_suffix(".cpp")]
    for filename, instance in forms:
        source = Path(filename)
        sources.append(source)
        check_form(source, instance, source.with_suffix(".h"))
    dependencies = ["$(RESFILES)"] + [Path(f).stem + ".dfm" for f, _ in forms]
    if not forms or sorted(dependencies) != sorted(fields["RESDEPEN"].split()):
        raise ValueError("Form dependencies disagree with USEFORM")
    sources += [Path(f) for f in re.findall(r'USEASM\("([^"]+)"\)', main)]
    if sorted(p.stem + ".obj" for p in sources) != sorted(fields["OBJFILES"].split()):
        raise ValueError("Source files disagree with OBJFILES")


def method(source, name):
    # C++Builder puts the opening and closing braces of each method in column one.
    code = source.read_text(encoding="latin-1")
    pattern = rf"^\w+ (?:__fastcall )?\w+::{name}\([^)]*\)\s*^\{{.*?^\}}"
    match = re.search(pattern, code, re.M | re.S)
    if not match:
        raise ValueError(f"Cannot locate {name} in {source}")
    line = code.count("\n", 0, match.start()) + 1
    return f'#line {line} "{source}"\n{match.group()}\n'


check_project()
build = Path("build")
build.mkdir(exist_ok=True)
source = Path("nesgfx.cpp")
methods = ["DecompressBitmap", "GetBP"]
parts = [method(source, name) for name in methods]

# Open1Click also talks to Windows. Compile just its tile conversion section.
def conversion(path, name):
    code = path.read_text(encoding="latin-1")
    start = code.index("BYTE CHR[0x4000]")
    end = code.index("// Create filenames", start)
    line = code.count("\n", 0, start) + 1
    return f"""Tiles TForm1::{name}(BYTE *ptr) {{
    [[maybe_unused]] int bmpos;
#line {line} "{path}"
{code[start:end]}
return {{{{CHR, CHR + chrpos}}, {{NameTable, NameTable + ntpos}}}};
}}
"""


earlier = Path("variants/2001/nesgfx.cpp")
check_form(earlier, "Form1", Path("nesgfx.h"))
parts.extend([conversion(source, "convert"), conversion(earlier, "convert2001")])
(build / "methods.inc").write_text("".join(parts), encoding="utf-8")
