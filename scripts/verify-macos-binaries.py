#!/usr/bin/env python3
"""Verify macOS architectures and deployment targets for the GDExtension and Cocoa."""

import argparse
import os
import re
import subprocess
import sys
from pathlib import Path


def version_components(version):
    """Return the major, minor, and patch numbers as a list of integers."""
    # Treat an omitted patch version as zero when comparing deployment targets.
    parts = [int(part) for part in version.split(".")]
    return parts + [0] * (3 - len(parts))


def fail(binary, message):
    if os.environ.get("GITHUB_ACTIONS") == "true":
        sys.exit(f"::error file={binary}::{message}")
    sys.exit(f"{binary}: {message}")


def load_commands(binary):
    """Check for arm64 and x86_64 slices and read the Mach-O load commands for each."""
    architectures = subprocess.check_output(["lipo", "-archs", binary], text=True).split()

    for arch in ("arm64", "x86_64"):
        if arch not in architectures:
            fail(binary, f"Missing {arch} slice")

        yield arch, subprocess.check_output(["otool", "-arch", arch, "-l", binary], text=True)


def verify_extension(binary, expected):
    """Check that both extension slices declare the minimum macOS version from SConstruct."""
    for arch, commands in load_commands(binary):
        match = re.search(r"\bminos ([\d.]+)", commands)
        actual = match[1] if match else "none"
        if actual != expected:
            fail(binary, f"Expected {arch} minimum macOS version {expected}, found {actual}")


def verify_cocoa(archive, expected):
    """Check each Cocoa object because ld can link one that requires a newer macOS than the dylib declares."""
    limit = version_components(expected)

    for arch, commands in load_commands(archive):
        members = commands.split(f"\n{archive}(")[1:]
        if not members:
            fail(archive, f"No archive members found for {arch}")

        for member in members:
            name, _, headers = member.partition("):\n")
            # Older Mach-O objects record the minimum in LC_VERSION_MIN_MACOSX.
            match = re.search(
                r"(?:\bminos |LC_VERSION_MIN_MACOSX\s+cmdsize \d+\s+version )([\d.]+)",
                headers,
            )
            if not match:
                fail(archive, f"{name} ({arch}) has no deployment target")

            minimum = match[1]
            if version_components(minimum) > limit:
                fail(archive, f"{name} ({arch}) requires macOS {minimum}, supported minimum is {expected}")


def main():
    argparse.ArgumentParser(description=__doc__).parse_args()

    root = Path(__file__).resolve().parents[1]
    match = re.search(r'^MACOS_MIN_VERSION = "([\d.]+)"$', (root / "SConstruct").read_text(), re.MULTILINE)
    if not match:
        sys.exit("Could not find MACOS_MIN_VERSION in SConstruct")
    expected = match[1]

    bin_dir = root / "project/addons/sentry/bin/macos"
    extensions = sorted(bin_dir.glob("libsentry.macos.*.dylib"))
    if not extensions:
        sys.exit(f"No macOS GDExtension binaries found in {bin_dir}")

    for binary in extensions:
        verify_extension(binary, expected)

    archive = root / "modules/sentry-cocoa/build/macosx/lib/SentryObjC/macosx/libSentryObjC-Debug.a"
    verify_cocoa(archive, expected)


if __name__ == "__main__":
    main()
