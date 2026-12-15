"""The functions of a project, with where they are and how well they are
documented, read from Doxygen's XML output.

Doxygen already parses C++ for the documentation build, and it is one of the
template's required tools, so the index reuses it instead of a parser of its
own.
"""

from __future__ import annotations

import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET
from dataclasses import dataclass, field
from pathlib import Path

_SOURCE_PATTERNS = "*.h *.hh *.hpp *.hxx *.ipp *.tpp *.inl *.c *.cc *.cpp *.cxx"


@dataclass
class Function:
    name: str  # qualified, e.g. fluxion::Matrix::dot
    signature: str  # name plus argument list, which tells overloads apart
    file: str  # where it is declared, relative to the repository
    line: int
    body_file: str | None  # where its body is; None for a declaration without one
    body_start: int
    body_end: int
    public: bool  # declared in a public header
    is_template: bool
    docs: str  # complete | partial | none
    docs_missing: list[str] = field(default_factory=list)


@dataclass
class Type:
    """A class, struct or union, for the documentation checks."""

    name: str  # qualified
    file: str
    line: int
    public: bool
    docs: str  # complete | partial | none
    docs_missing: list[str] = field(default_factory=list)


EXAMPLE = "@code example"
_TYPE_KINDS = ("class", "struct", "union")


def run_doxygen(root: Path, inputs: list[str], out_dir: Path, doxygen: str = "doxygen") -> Path:
    """Write Doxygen XML for every function in `inputs`, documented or not,
    and return the XML directory."""
    config = "\n".join(
        [
            f"INPUT = {' '.join(str(root / i) for i in inputs)}",
            "RECURSIVE = YES",
            f"FILE_PATTERNS = {_SOURCE_PATTERNS}",
            "EXTRACT_ALL = YES",
            "EXTRACT_PRIVATE = YES",
            "EXTRACT_STATIC = YES",
            "EXTRACT_ANON_NSPACES = YES",
            "GENERATE_HTML = NO",
            "GENERATE_LATEX = NO",
            "GENERATE_XML = YES",
            f"OUTPUT_DIRECTORY = {out_dir}",
            f"STRIP_FROM_PATH = {root}",
            "QUIET = YES",
            "WARNINGS = NO",
        ]
    )
    subprocess.run([doxygen, "-"], input=config, text=True, check=True, cwd=root, capture_output=True)
    return out_dir / "xml"


def _text(node: ET.Element | None) -> str:
    return "".join(node.itertext()).strip() if node is not None else ""


def _needs_return_doc(member: ET.Element) -> bool:
    """True when the function returns a value: not void, and not a
    constructor or destructor (which have no type)."""
    kind_words = {"constexpr", "consteval", "static", "inline", "virtual", "explicit", "friend"}
    words = [w for w in re.split(r"\s+", _text(member.find("type"))) if w and w not in kind_words]
    if not words:
        return False
    return not (words[-1] == "void" and "*" not in "".join(words))


def _has_example(node: ET.Element) -> bool:
    """True when the comment holds a code block (`@code` ... `@endcode`)."""
    return node.find("detaileddescription//programlisting") is not None or node.find("briefdescription//programlisting") is not None


def _docs(member: ET.Element, needs_example: bool = False) -> tuple[str, list[str]]:
    """Whether the function has a brief, an @param per parameter, an @return
    if it returns a value and, if `needs_example`, a code example."""
    missing = []
    has_brief = bool(_text(member.find("briefdescription")))
    if not has_brief:
        missing.append("brief")
    documented = {_text(n) for n in member.iterfind(".//parameterlist[@kind='param']//parametername")}
    for p in member.iterfind("param"):
        name = _text(p.find("declname"))
        if name and name not in documented:
            missing.append(f"@param {name}")
    if _needs_return_doc(member) and member.find(".//simplesect[@kind='return']") is None:
        missing.append("@return")
    if needs_example and not _has_example(member):
        missing.append(EXAMPLE)
    if not missing:
        return "complete", []
    has_any = has_brief or bool(documented) or _text(member.find("detaileddescription"))
    return ("partial" if has_any else "none"), missing


def _function(member: ET.Element, scope: str, public_paths: list[str], needs_example: bool = False) -> Function:
    loc = member.find("location")  # Doxygen's schema requires one on every member
    name = _text(member.find("name"))
    qualified = f"{scope}::{name}" if scope else name
    file = loc.get("declfile") or loc.get("file", "")
    docs, docs_missing = _docs(member, needs_example)
    return Function(
        name=qualified,
        signature=qualified + _text(member.find("argsstring")),
        file=file,
        line=int(loc.get("declline") or loc.get("line") or 0),
        body_file=loc.get("bodyfile"),
        body_start=int(loc.get("bodystart") or 0),
        body_end=int(loc.get("bodyend") or 0),
        public=any(file.startswith(p) for p in public_paths),
        is_template=member.find("templateparamlist") is not None,
        docs=docs,
        docs_missing=docs_missing,
    )


def _compounds(xml_dir: Path):
    for path in sorted(xml_dir.glob("*.xml")):
        if path.name in ("index.xml", "Doxyfile.xml"):
            continue
        yield from ET.parse(path).getroot().iterfind("compounddef")


def parse(xml_dir: Path, public_paths: list[str], require_examples: bool = False) -> list[Function]:
    """Every function member in the XML, once each, sorted by name. With
    `require_examples`, a free function (not a member of a class) is only
    fully documented with a code example."""
    seen: dict[str, Function] = {}
    for compound in _compounds(xml_dir):
        kind = compound.get("kind")
        scope = _text(compound.find("compoundname")) if kind in ("namespace", *_TYPE_KINDS) else ""
        free = kind not in _TYPE_KINDS
        for member in compound.iterfind(".//memberdef[@kind='function']"):
            f = _function(member, scope, public_paths, require_examples and free)
            # A function declared in a header and defined in a source file
            # appears in both files' XML: keep one, public if either is.
            old = seen.get(f.signature)
            if old is not None and (old.public or not f.public):
                continue
            seen[f.signature] = f
    return sorted(seen.values(), key=lambda f: (f.name, f.signature))


def parse_types(xml_dir: Path, public_paths: list[str], require_examples: bool = False) -> list[Type]:
    """Every class, struct and union in the XML with its documentation: a
    brief and, with `require_examples`, a code example."""
    types = []
    for compound in _compounds(xml_dir):
        if compound.get("kind") not in _TYPE_KINDS:
            continue
        loc = compound.find("location")
        file = loc.get("file", "") if loc is not None else ""
        missing = []
        has_brief = bool(_text(compound.find("briefdescription")))
        if not has_brief:
            missing.append("brief")
        if require_examples and not _has_example(compound):
            missing.append(EXAMPLE)
        docs = "complete" if not missing else "partial" if has_brief or _text(compound.find("detaileddescription")) else "none"
        types.append(
            Type(
                name=_text(compound.find("compoundname")),
                file=file,
                line=int(loc.get("line") or 0) if loc is not None else 0,
                public=any(file.startswith(p) for p in public_paths),
                docs=docs,
                docs_missing=missing,
            )
        )
    return sorted(types, key=lambda t: t.name)


def collect(
    root: Path, inputs: list[str], public_paths: list[str], doxygen: str = "doxygen", require_examples: bool = False
) -> tuple[list[Function], list[Type]]:
    with tempfile.TemporaryDirectory() as tmp:
        xml = run_doxygen(root, inputs, Path(tmp), doxygen)
        return parse(xml, public_paths, require_examples), parse_types(xml, public_paths, require_examples)
