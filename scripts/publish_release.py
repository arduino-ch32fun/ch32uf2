#!/usr/bin/env python3
"""Publish the CH32UF2 archive and checksum as a dated release."""

import argparse
from datetime import date
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
from urllib.error import HTTPError
from urllib.parse import urlencode
from urllib.request import Request, urlopen


def release_client(provider):

    api = os.environ["RELEASE_API"].rstrip("/") + "/repos/" + os.environ["RELEASE_REPOSITORY"]
    token = os.environ.get("RELEASE_TOKEN", "").strip()
    if not token:
        raise ValueError("Set RELEASE_TOKEN to a token with repository write access")

    authorization = ("Bearer " if provider == "github" else "token ") + token

    def request(method, path, payload=None):

        headers = {"Authorization": authorization, "Accept": "application/json"}
        body = None
        if payload is not None:
            body = json.dumps(payload).encode()
            headers["Content-Type"] = "application/json"
        req = Request(api + path, body, headers, method=method)

        with urlopen(req, timeout=60) as response:
            data = response.read()
            return json.loads(data) if data else None

    repository = request("GET", "")
    if provider == "gitea" and not repository.get("has_releases"):
        raise ValueError("Releases are disabled in this Gitea repository. Enable Releases in the repository settings.")

    return api, authorization, request


def find(request, path):

    try:
        return request("GET", path)
    except HTTPError as error:
        if error.code != 404:
            raise
        return None


def publish(provider, api, authorization, request):

    tag = os.environ["RELEASE_TAG"]
    release_date = date.fromisoformat(tag)
    if tag != release_date.isoformat():
        raise ValueError("RELEASE_TAG must use YYYY-MM-DD")

    version = f"{release_date.year}.{release_date.month}.{release_date.day}"
    archive = Path(f"dist/tool-ch32uf2-{version}.tar.gz")
    checksum = archive.with_suffix(".gz.sha256")

    # Verify both files before creating the remote tag or release.
    with archive.open("rb") as stream:
        digest = hashlib.file_digest(stream, "sha256").hexdigest()

    if checksum.read_text().strip() != f"{digest}  {archive.name}":
        raise ValueError(f"Checksum mismatch for {archive.name}")

    if find(request, f"/releases/tags/{tag}"):
        raise ValueError(f"A release already exists for {tag}")

    commit = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()

    # Reuse a tag left by an earlier run only when it identifies the built source.
    if provider == "github":
        existing = find(request, f"/git/ref/tags/{tag}")
        if existing:
            target = existing["object"]
            while target["type"] == "tag":
                target = request("GET", f"/git/tags/{target['sha']}")["object"]
            tagged_commit = target["sha"] if target["type"] == "commit" else None
        else:
            request("POST", "/git/refs", {"ref": f"refs/tags/{tag}", "sha": commit})
    else:
        existing = find(request, f"/tags/{tag}")
        if existing:
            tagged_commit = existing["commit"]["sha"]
        else:
            request("POST", "/tags", {"tag_name": tag, "target": commit})

    if existing and tagged_commit != commit:
        raise ValueError(f"Tag {tag} points to a different commit than the package")

    release = request("POST", "/releases", {
        "tag_name": tag,
        "target_commitish": commit,
        "name": tag,
        "body": "CH32UF2 bootloader binaries and ELF files, ch32fun application helpers, a PlatformIO manifest, and a SHA-256 checksum.",
        "draft": True,
    })
    release_path = f"/releases/{release['id']}"

    # Keep the release private until both uploads succeed. GitHub takes raw bytes and Gitea takes multipart form data.
    for asset in (archive, checksum):
        query = urlencode({"name": asset.name})

        if provider == "github":
            url = release["upload_url"].split("{", 1)[0] + "?" + query
            upload = ["--header", "Content-Type: application/octet-stream", "--data-binary", f"@{asset}"]
        else:
            url = f"{api}{release_path}/assets?{query}"
            upload = ["--form", f"attachment=@{asset}"]

        # Pass credentials through stdin so they stay out of the process arguments.
        config = "header = " + json.dumps("Authorization: " + authorization) + "\n"
        result = subprocess.run(
            ["curl", "--fail", "--silent", "--show-error", "--max-time", "300", "--config", "-", *upload, url],
            input=config,
            stdout=subprocess.PIPE,
            text=True,
            check=True,
        )
        uploaded = json.loads(result.stdout)

        if uploaded["name"] != asset.name or uploaded["size"] != asset.stat().st_size:
            raise ValueError(f"Upload verification failed for {asset.name}")

    published = request("PATCH", release_path, {"draft": False})
    print(f"Published {published['html_url']}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("provider", choices=("github", "gitea"))
    parser.add_argument("--check", action="store_true", help="Check release configuration without publishing")
    args = parser.parse_args()

    try:
        client = release_client(args.provider)
        if args.check:
            print("Release configuration check passed")
        else:
            publish(args.provider, *client)
    except ValueError as error:
        sys.exit(str(error))
    except HTTPError as error:
        detail = error.read().decode(errors="replace").replace(os.environ["RELEASE_TOKEN"].strip(), "[redacted]")
        sys.exit(f"Release API returned HTTP {error.code}: {detail}")
