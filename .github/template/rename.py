#!/usr/bin/env python3
"""Turns a fresh copy of the template into the project it was created for.

    rename.py <owner> <repository name> <repository url> <description>

Replaces the placeholder project name `myproject` everywhere, moves
include/myproject, installs the project README and removes the files that
only belong to the template. Run by .github/workflows/template-janitor.yml.
"""

import os
import pathlib
import re
import shutil
import subprocess
import sys

TEMPLATE_DIR = pathlib.Path(".github/template")
JANITOR = pathlib.Path(".github/workflows/template-janitor.yml")
PLACEHOLDER = re.compile("myproject", re.IGNORECASE)


def main() -> None:
    owner, project, url, description = sys.argv[1:5]
    # CMake target and C++ namespace names cannot contain '-' or '.'
    safe_project = re.sub(r"[^A-Za-z0-9_]", "_", project)
    if safe_project[0].isdigit():
        safe_project = "_" + safe_project

    readme = (TEMPLATE_DIR / "README.md").read_text()
    readme = readme.replace("%%myorg%%", owner).replace("%%myproject%%", project)
    readme = readme.replace("%%description%%", description)
    readme = PLACEHOLDER.sub(safe_project, readme)

    tracked = subprocess.run(["git", "ls-files", "-z"], check=True, capture_output=True, text=True).stdout
    for name in filter(None, tracked.split("\0")):
        path = pathlib.Path(name)
        if TEMPLATE_DIR in path.parents or path == JANITOR or not path.is_file():
            continue
        try:
            text = path.read_text()
        except UnicodeDecodeError:
            continue
        renamed = PLACEHOLDER.sub(safe_project, text).replace("%%myurl%%", url)
        if renamed != text:
            path.write_text(renamed)

    pathlib.Path("include/myproject").rename(pathlib.Path("include") / safe_project)
    pathlib.Path("README.md").write_text(readme)

    for name in (TEMPLATE_DIR / "removal-list").read_text().split():
        path = pathlib.Path(name)
        if path.is_dir():
            shutil.rmtree(path)
        else:
            path.unlink()
    shutil.rmtree(TEMPLATE_DIR)

    # Tell the following workflow steps the new name
    if "GITHUB_ENV" in os.environ:
        with open(os.environ["GITHUB_ENV"], "a") as env_file:
            env_file.write(f"SAFE_PROJECT={safe_project}\n")

    print(f"Renamed the project to {safe_project}")


if __name__ == "__main__":
    main()
