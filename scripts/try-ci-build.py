#!/usr/bin/env python3
"""Try the CI build of a PR in a scratch copy of the demo project.

Downloads the latest available CI packages for the PR's head commit
and unpacks the demo project into ci_builds/pr_<number>/project. The working
tree is not touched. Serves the component zips on 127.0.0.1, where the patched
project's index says to download them, so that components can be installed in
the editor (Project > Tools > Sentry > Manage Components).

A build is downloaded once and reused until the PR gets a new CI build.
Delete ci_builds/ to free the space.

Requires gh.
"""

import argparse
import functools
import http.server
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import threading
import zipfile
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
BUILDS_DIR = REPO_ROOT / "ci_builds"
INDEX_IN_PROJECT = "addons/sentry/components/index.json"


def run(*command):
    """Run a command in the repository root and return its output."""
    return subprocess.check_output(command, cwd=REPO_ROOT, text=True).strip()


def find_pull_request(number):
    """Return the number and head commit of the given PR, or of the current branch's."""
    selector = [number] if number else []
    pr = json.loads(run("gh", "pr", "view", *selector, "--json", "number,headRefOid,title"))
    commit = pr["headRefOid"]
    print(f"#{pr['number']} {pr['title']}")

    if not number and commit != run("git", "rev-parse", "HEAD"):
        print(f"Warning: the CI build is of {commit[:8]}, not of the local HEAD", file=sys.stderr)
    return pr["number"], commit


def find_packages_artifact(commit):
    """Return the latest CI run with downloadable packages and the artifact name."""
    print(f"Looking for CI packages for {commit[:8]}...")
    runs = json.loads(run("gh", "run", "list", "--commit", commit, "--workflow", "ci.yml", "--json", "databaseId"))
    # package.yml uploads the packages as its final step. Check for that artifact
    # directly, since listing all jobs in a large CI run can time out (HTTP 502).
    # Its name is github.sha, which can be a temporary merge SHA on PRs.
    expired_run = None
    for ci_run in runs:
        run_id = ci_run["databaseId"]
        artifacts = json.loads(run("gh", "api", f"repos/{{owner}}/{{repo}}/actions/runs/{run_id}/artifacts"))
        for artifact in artifacts["artifacts"]:
            if not re.fullmatch(r"[0-9a-f]{40}", artifact["name"]):
                continue
            if artifact["expired"]:
                expired_run = expired_run or run_id
                continue
            print(f"Found CI run {run_id}")
            return run_id, artifact["name"]

    if expired_run:
        sys.exit(f"Error: the packages of CI run {expired_run} have expired; rerun CI on the PR")
    sys.exit(f"Error: no CI packages available for {commit[:8]} yet")


def is_build_of(project, artifact):
    """Tell whether the scratch project holds the build that the artifact contains."""
    try:
        index = json.loads((project / INDEX_IN_PROJECT).read_text())
    except (OSError, ValueError):
        return False
    # Packages carry the version "<version>+<short SHA>" of the commit CI built,
    # which is the commit the artifact is named after.
    shas = (component["version"].partition("+")[2] for component in index["components"])
    return any(sha and artifact.startswith(sha) for sha in shas)


def download_build(build, run_id, artifact):
    """Replace the build directory with the packages of the CI run and the unpacked demo project."""
    packages = build / "packages"
    shutil.rmtree(build, ignore_errors=True)
    packages.mkdir(parents=True)
    # Keeps the builds out of git on branches that do not ignore them yet.
    (BUILDS_DIR / ".gitignore").write_text("*\n")

    print(f"Downloading the packages of CI run {run_id}. Have faith, the bytes are coming...")
    try:
        subprocess.check_call(
            ["gh", "run", "download", str(run_id), "--name", artifact, "--dir", packages], cwd=REPO_ROOT
        )
    finally:
        # Restore cursor: gh hides it while downloading and leaves it hidden when interrupted.
        if sys.stderr.isatty():
            sys.stderr.write("\033[?25h")
            sys.stderr.flush()

    demo_zips = sorted(packages.glob("sentry-godot-demo-project-*.zip"))
    if not demo_zips:
        sys.exit(f"Error: no demo project package in {packages}")
    # Unpacked aside, so that an interrupted run does not leave a project that looks complete.
    partial = build / "project.partial"
    with zipfile.ZipFile(demo_zips[0]) as demo:
        demo.extractall(partial)
    partial.rename(build / "project")


def point_component_index_at(project, base_url):
    """Make the scratch project download its components from the local server."""
    index_path = project / INDEX_IN_PROJECT
    index = json.loads(index_path.read_text())
    for component in index["components"]:
        # Keeps the file name of the URL, with its '+' encoded.
        component["url"] = f"{base_url}/{component['url'].rsplit('/', 1)[-1]}"
    index_path.write_text(json.dumps(index, indent=2) + "\n")

    print("\nComponents:")
    for component in index["components"]:
        print(f"  {component['id']} {component['version']}")


def serve_and_launch(packages, port, godot, project):
    """Serve the component zips until interrupted. With Godot given, open the project in the editor
    and serve until it exits instead."""
    handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=packages)
    # Godot may resolve localhost to ::1 and fail to reach the IPv4 listener.
    with http.server.ThreadingHTTPServer(("127.0.0.1", port), handler) as server:
        host, bound_port = server.server_address
        base_url = f"http://{host}:{bound_port}"
        point_component_index_at(project, base_url)
        if not godot:
            print(f"Serving on {base_url}; press Ctrl-C to stop")
            try:
                server.serve_forever()
            except KeyboardInterrupt:
                print()
            return

        threading.Thread(target=server.serve_forever, daemon=True).start()
        print(f"Serving on {base_url} until the editor exits")
        editor = subprocess.Popen([godot, "--path", project, "--editor"])
        try:
            editor.wait()
        except KeyboardInterrupt:
            print()
        finally:
            # Also when the script is terminated: --cleanup must not delete the project under a running editor.
            if editor.poll() is None:
                editor.terminate()
                editor.wait()
        server.shutdown()


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument(
        "pr", nargs="?", help="pull request number (default: PR of the current branch)"
    )
    parser.add_argument(
        "--launch",
        action="store_true",
        help="open the scratch project in the editor;"
        ' uses the GODOT environment variable, or "godot" in PATH',
    )
    parser.add_argument(
        "--cleanup", action="store_true", help="delete the local PR build when done"
    )
    parser.add_argument("--port", type=int, default=8000, help="port to serve the zips on (default: 8000)")
    args = parser.parse_args()

    if not shutil.which("gh"):
        sys.exit("Error: gh is required")

    # Lets --cleanup run when the script is terminated, so the finally block runs.
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(143))

    build = None
    cleanup = args.cleanup
    try:
        number, commit = find_pull_request(args.pr)
        run_id, artifact = find_packages_artifact(commit)
        build = BUILDS_DIR / f"pr_{number}"
        project = build / "project"

        if is_build_of(project, artifact):
            print(f"Using the build of {commit[:8]} already in {build}")
        else:
            download_build(build, run_id, artifact)

        print(f'Component zips for "Install from File" are in {build / "packages"}')
        godot = None
        if args.launch:
            godot = shutil.which(os.environ.get("GODOT") or "godot")
            if not godot:
                # Keeps the build, so that the next run does not download it again.
                cleanup = False
                sys.exit(
                    "Error: Godot executable not found; set the GODOT environment variable."
                    f" The build is in {build}"
                )
        else:
            print(f'Open the project with: godot --path "{project}" --editor')
        print()

        serve_and_launch(build / "packages", args.port, godot, project)
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
    except KeyboardInterrupt:
        sys.exit(130)
    finally:
        if cleanup and build:
            shutil.rmtree(build, ignore_errors=True)
            print(f"Deleted {build}")


if __name__ == "__main__":
    main()
