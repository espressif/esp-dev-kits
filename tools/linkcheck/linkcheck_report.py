# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
# SPDX-License-Identifier: Apache-2.0

"""Structured results shared by scheduled link collectors and confirmation."""

import concurrent.futures
import json
from datetime import datetime, timezone
from pathlib import Path
from urllib.error import HTTPError, URLError
from urllib.parse import unquote, urldefrag, urlsplit
from urllib.request import Request, urlopen

MISSING_CODES = (404, 410)


def utc_now():
    return datetime.now(timezone.utc).isoformat()


def write_report(path, results, errors=()):
    report = dict(
        complete=not errors,
        checked_at=utc_now(),
        results=results,
        errors=list(errors),
    )
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    return report


def read_report(path):
    report = json.loads(Path(path).read_text(encoding="utf-8"))
    if report.get("complete") is not True or report.get("errors"):
        raise ValueError("Incomplete report {}: {}".format(path, report.get("errors")))
    if not isinstance(report.get("results"), list):
        raise ValueError("Missing result list: {}".format(path))
    for result in report["results"]:
        if (result.get("status") not in ("ok", "missing", "inconclusive", "ignored")
                or result.get("kind") not in ("web", "file")
                or not result.get("url") or not result.get("locations")):
            raise ValueError("Invalid link result: {}".format(path))
    return report


def check_web_url(url, timeout=30):
    """Use GET (following redirects); only 404/410 are missing candidates."""
    result = {"kind": "web", "url": urldefrag(url)[0], "checked_at": utc_now()}
    try:
        request = Request(result["url"], headers={"User-Agent": "esp-dev-kits-linkcheck/1.0"})
        with urlopen(request, timeout=timeout) as response:
            code = response.getcode()
            result.update(status="ok" if 200 <= code < 300 else "inconclusive",
                          code=code, detail="HTTP {}".format(code))
    except HTTPError as error:
        result.update(status="missing" if error.code in MISSING_CODES else "inconclusive",
                      code=error.code, detail="HTTP {}".format(error.code))
        error.close()
    except (URLError, OSError, ValueError) as error:
        result.update(status="inconclusive", code=None, detail=str(error))
    return result


def check_web_urls(urls):
    urls = sorted(set(urls))
    with concurrent.futures.ThreadPoolExecutor(max_workers=8) as executor:
        return dict(zip(urls, executor.map(check_web_url, urls)))


def local_target(root, source, url):
    """Resolve repository-relative Markdown paths, ignoring queries/anchors."""
    parsed = urlsplit(url)
    path = unquote(parsed.path)
    if path.startswith("/"):
        return Path(root) / path.lstrip("/")
    return Path(root) / Path(source).parent / path


def check_local_link(root, source, url):
    target = local_target(root, source, url)
    exists = target.exists()
    return dict(kind="file", url=url, status="ok" if exists else "missing", code=None,
                detail="File exists" if exists else "Repository file not found", checked_at=utc_now())


def result_key(result):
    if result["kind"] == "web":
        return "web:" + urldefrag(result["url"])[0]
    # The same relative URL in two different source directories is not the same link.
    return "file:" + result["locations"][0]["file"] + ":" + result["url"]


def merge_results(results):
    merged = {}
    # Keep the worst observation so a later success cannot hide a failure
    # that still needs a GET probe or the 30-minute confirmation.
    priority = {"ignored": 0, "ok": 1, "inconclusive": 2, "missing": 3}
    for result in results:
        key = result_key(result)
        if key not in merged:
            merged[key] = dict(result, locations=list(result["locations"]))
            continue
        old = merged[key]
        locations = old["locations"] + result["locations"]
        if priority[result["status"]] > priority[old["status"]]:
            merged[key] = dict(result)
        merged[key]["locations"] = locations
    for result in merged.values():
        unique = {json.dumps(loc, sort_keys=True): loc for loc in result["locations"]}
        result["locations"] = [unique[key] for key in sorted(unique)]
    return [merged[key] for key in sorted(merged)]
