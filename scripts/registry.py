"""Compare a release bundle with registry records. Never skip a conflicting upload."""

import base64
import hashlib
import json
import os
import shutil
import sys
import time
from pathlib import Path
from urllib.error import HTTPError
from urllib.request import Request, urlopen

from inventory import MODULE, digest
from validate import NAME, check


def read(url, token=None):
    request = Request(url)
    if token:
        # Registry tarballs may redirect to a different storage origin.
        request.add_unredirected_header("Authorization", f"Bearer {token}")
    try:
        with urlopen(request, timeout=30) as response:
            return response.read()
    except HTTPError as error:
        if error.code == 404:
            return None
        raise


def compare(expected, published):
    for name, checksum in published.items():
        check(
            name in expected and expected[name] == checksum,
            f"registry conflict: {name}",
        )
    return expected.keys() - published.keys()


def missing(registry, directory, version):
    if registry == "pypi":
        files = [*directory.glob("*.whl"), directory / f"{MODULE}-{version}.tar.gz"]
        data = read(f"https://pypi.org/pypi/{NAME}/{version}/json")
        published = (
            {
                entry["filename"]: entry["digests"]["sha256"]
                for entry in json.loads(data)["urls"]
            }
            if data
            else {}
        )
        return compare({p.name: digest(p) for p in files}, published)
    if registry == "crates":
        crate = directory / f"{NAME}-{version}.crate"
        data = read(f"https://index.crates.io/de/ko/{NAME}")
        entries = [json.loads(line) for line in (data or b"").splitlines()]
        published = {crate.name: e["cksum"] for e in entries if e["vers"] == version}
        return compare({crate.name: digest(crate)}, published)
    host = {"npm": "registry.npmjs.org", "github": "npm.pkg.github.com"}[registry]
    token = os.environ["NODE_AUTH_TOKEN"] if registry == "github" else None
    data = read(f"https://{host}/@dekobon%2ftree-sitter-perl", token)
    versions = json.loads(data)["versions"] if data else {}
    package = directory / f"{NAME}-{version}.tgz"
    if version not in versions:
        return {package.name}
    dist = versions[version]["dist"]
    integrity = (
        "sha512-"
        + base64.b64encode(hashlib.sha512(package.read_bytes()).digest()).decode()
    )
    if dist.get("integrity"):
        return compare({package.name: integrity}, {package.name: dist["integrity"]})
    # Some registries omit integrity. Compare the actual archive instead.
    check(dist["tarball"].startswith(f"https://{host}/"), "unexpected tarball origin")
    check(
        read(dist["tarball"], token) == package.read_bytes(),
        "registry tarball mismatch",
    )
    return set()


if __name__ == "__main__":
    registry, version, mode = sys.argv[1:]
    directory = Path("bundle")
    if mode == "verify":
        # Registry metadata can lag behind a successful upload. A conflicting
        # digest still raises immediately; never retry the upload here.
        for attempt in range(13):
            pending = missing(registry, directory, version)
            if not pending or attempt == 12:
                break
            time.sleep(15)
        check(
            not pending,
            f"{registry}: missing {sorted(pending)}; retry verification after propagation",
        )
    elif mode == "stage":
        pending = missing(registry, directory, version)
        Path("pending").mkdir()
        for name in pending:
            shutil.copyfile(directory / name, Path("pending") / name)
        print(f"publish={'true' if pending else 'false'}")
    else:
        raise ValueError(mode)
