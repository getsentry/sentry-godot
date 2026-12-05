#!/usr/bin/env python3
"""Set up the demo project for testing SDK components on a development machine.

Give the demo project a component index and serve the component zips on
localhost, so that components can be installed, updated and removed in the
editor (Project > Tools > Sentry > Manage Components). Serves until interrupted.

By default, the components are packaged from the local build in project/.
A tree built for one platform holds only some of them.
"""

import argparse
import functools
import http.server
import json
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
COMPONENTS_DIR = REPO_ROOT / "project/addons/sentry/components"
INDEX_IN_ZIP = "addons/sentry/components/index.json"


def run(*command):
    """Run a command in the repository root and return its output."""
    return subprocess.check_output(command, cwd=REPO_ROOT, text=True).strip()


def package_local_build(output, base_url):
    """Package the components of the local build and return the directory with the zips."""
    packages = output / "local"
    shutil.rmtree(packages, ignore_errors=True)
    subprocess.check_call(
        ["scripts/package.sh", "--allow-missing", "--base-url", base_url, "--output", packages],
        cwd=REPO_ROOT,
    )
    return packages


def download_ci_packages(output):
    """Download the packages of the last successful CI run and return the directory with the zips."""
    if not shutil.which("gh"):
        sys.exit("Error: gh is required for --from-ci")

    branch = run("git", "branch", "--show-current")
    if not branch:
        sys.exit("Error: not on a branch")
    runs = json.loads(
        run(
            "gh", "run", "list", "--branch", branch, "--workflow", "ci.yml",
            "--status", "success", "--limit", "1", "--json", "databaseId,headSha",
        )
    )
    if not runs:
        sys.exit(f"Error: no successful CI run on branch {branch}")
    run_id, run_sha = runs[0]["databaseId"], runs[0]["headSha"]
    if run_sha != run("git", "rev-parse", "HEAD"):
        print(f"Warning: CI run {run_id} was built from {run_sha[:8]}, not from HEAD", file=sys.stderr)

    packages = output / f"ci-{run_id}"
    if packages.is_dir():
        print(f"Using the packages already in {packages}")
        return packages

    # CI names the packages artifact after github.sha. In a pull request run that
    # is GitHub's temporary merge commit, not the branch head, so the name cannot
    # be derived from the local checkout: look for an artifact named like a SHA.
    artifacts = json.loads(run("gh", "api", f"repos/{{owner}}/{{repo}}/actions/runs/{run_id}/artifacts"))
    names = [a["name"] for a in artifacts["artifacts"] if re.fullmatch(r"[0-9a-f]{40}", a["name"])]
    if not names:
        sys.exit(f"Error: CI run {run_id} has no packages artifact")

    print(f"Downloading the packages of CI run {run_id}...")
    partial = packages.with_name(packages.name + ".partial")
    shutil.rmtree(partial, ignore_errors=True)
    subprocess.check_call(
        ["gh", "run", "download", str(run_id), "--name", names[0], "--dir", partial], cwd=REPO_ROOT
    )
    partial.rename(packages)
    return packages


def install_index(packages, base_url):
    """Copy the index of the addon package into the project, pointing its URLs at the local server."""
    addon_zips = sorted(packages.glob("sentry-godot-[0-9]*.zip"))
    if not addon_zips:
        sys.exit(f"Error: no addon package in {packages}")
    with zipfile.ZipFile(addon_zips[0]) as addon:
        index = json.loads(addon.read(INDEX_IN_ZIP))

    for component in index["components"]:
        # Keeps the file name of the URL, with its '+' encoded.
        component["url"] = f"{base_url}/{component['url'].rsplit('/', 1)[-1]}"

    COMPONENTS_DIR.mkdir(parents=True, exist_ok=True)
    index_path = COMPONENTS_DIR / "index.json"
    index_path.write_text(json.dumps(index, indent=2) + "\n")
    (COMPONENTS_DIR / ".gdignore").touch()

    print(f"\nComponents in {index_path}:")
    for component in index["components"]:
        print(f"  {component['id']} {component['version']}")
    print(f'Component zips for "Install from File" are in {packages}\n')


def serve(packages, port):
    handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=packages)
    with http.server.ThreadingHTTPServer(("127.0.0.1", port), handler) as server:
        print(f"Serving on http://localhost:{port}; press Ctrl-C to stop")
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            print()


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument(
        "--from-ci",
        action="store_true",
        help="use the packages of the last successful CI run on the current branch instead:"
        " all components, but a large download; requires gh",
    )
    parser.add_argument(
        "--clean",
        action="store_true",
        help="remove the index and the installed records from the project, then exit;"
        " component files stay in place",
    )
    parser.add_argument("--port", type=int, default=8000, help="port to serve the zips on (default: 8000)")
    parser.add_argument(
        "--output",
        type=Path,
        default=REPO_ROOT / "out/dev-components",
        help="directory to keep the packages in (default: out/dev-components)",
    )
    args = parser.parse_args()

    if args.clean:
        shutil.rmtree(COMPONENTS_DIR, ignore_errors=True)
        print(f"Removed {COMPONENTS_DIR}")
        return

    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    base_url = f"http://localhost:{args.port}"

    try:
        packages = download_ci_packages(output) if args.from_ci else package_local_build(output, base_url)
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)

    install_index(packages, base_url)
    serve(packages, args.port)


if __name__ == "__main__":
    main()
