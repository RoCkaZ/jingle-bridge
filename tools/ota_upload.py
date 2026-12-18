#!/usr/bin/env python3
"""Upload firmware.bin to the Christmas light controller over HTTP OTA.

Examples:
  python tools/ota_upload.py .pio/build/beetle_esp32/firmware.bin
  python tools/ota_upload.py 192.168.4.1 .pio/build/beetle_esp32/firmware.bin
  python tools/ota_upload.py http://192.168.1.50/api/ota firmware.bin
"""

from __future__ import annotations

import mimetypes
import sys
import uuid
import urllib.error
import urllib.request
from pathlib import Path


def usage() -> None:
    print(__doc__.strip(), file=sys.stderr)


def normalize_url(target: str) -> str:
    if target.startswith("http://") or target.startswith("https://"):
        if target.rstrip("/").endswith("/api/ota"):
            return target
        return target.rstrip("/") + "/api/ota"
    return f"http://{target}/api/ota"


def multipart_body(field_name: str, filename: str, data: bytes) -> tuple[bytes, str]:
    boundary = f"----xmasota{uuid.uuid4().hex}"
    disposition = (
        f'Content-Disposition: form-data; name="{field_name}"; '
        f'filename="{filename}"'
    )
    content_type = mimetypes.guess_type(filename)[0] or "application/octet-stream"
    parts = [
        f"--{boundary}\r\n".encode(),
        f"{disposition}\r\n".encode(),
        f"Content-Type: {content_type}\r\n\r\n".encode(),
        data,
        f"\r\n--{boundary}--\r\n".encode(),
    ]
    return b"".join(parts), boundary


def main(argv: list[str]) -> int:
    if len(argv) == 2:
        host = "192.168.4.1"
        firmware = Path(argv[1])
    elif len(argv) == 3:
        host = argv[1]
        firmware = Path(argv[2])
    else:
        usage()
        return 2

    if not firmware.is_file():
        print(f"Firmware not found: {firmware}", file=sys.stderr)
        return 1

    url = normalize_url(host)
    raw = firmware.read_bytes()
    body, boundary = multipart_body("firmware", firmware.name, raw)
    print(f"Uploading {firmware} ({len(raw)} bytes) -> {url}")

    req = urllib.request.Request(
        url,
        data=body,
        method="POST",
        headers={
            "Content-Type": f"multipart/form-data; boundary={boundary}",
            "Content-Length": str(len(body)),
        },
    )
    try:
        with urllib.request.urlopen(req, timeout=180) as resp:
            text = resp.read().decode("utf-8", errors="replace")
            print(f"{resp.status}: {text}")
            return 0 if 200 <= resp.status < 300 else 1
    except urllib.error.HTTPError as exc:
        text = exc.read().decode("utf-8", errors="replace")
        print(f"HTTP {exc.code}: {text}", file=sys.stderr)
        return 1
    except Exception as exc:  # noqa: BLE001 — CLI surface
        print(f"Upload failed: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
