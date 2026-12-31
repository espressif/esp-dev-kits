# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
# SPDX-License-Identifier: Apache-2.0

"""Collect every Sphinx target/language and confirm persistent link failures."""

import argparse
import json
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path
from urllib.parse import urldefrag, urlsplit

# Reuse the documentation target mapping maintained by the CI selector.
sys.path.append(str(Path(__file__).resolve().parents[1] / 'ci'))

from linkcheck_report import (
    MISSING_CODES, check_local_link, check_web_urls, merge_results, read_report, write_report,
)
from select_doc_targets import KNOWN_TARGETS, REPO_ROOT

LANGUAGES = ('en', 'zh_CN')


def sphinx_results(output, language, target):
    sidecar = json.loads((output / 'locations.json').read_text(encoding='utf-8'))
    if sidecar.get('complete') is not True:
        raise ValueError('Sphinx did not complete: {}'.format(output))
    results = []
    for line in (output / 'output.json').read_text(encoding='utf-8').splitlines():
        record = json.loads(line)
        uri = record['uri']
        if urlsplit(uri).scheme not in ('http', 'https'):
            continue  # Sphinx's "local" entries include generated HTML, not repository files.
        locations = sidecar['locations'].get(uri)
        if not locations:
            raise ValueError('Missing source locations for {}'.format(uri))
        status = record['status']
        if status in ('working', 'redirected'):
            status = 'ok'
        elif status in ('ignored', 'unchecked'):
            status = 'ignored'
        else:
            status = 'inconclusive'
        results.append(dict(
            kind='web', url=urldefrag(uri)[0], status=status, code=record.get('code'),
            detail=record.get('info', ''),
            locations=[dict(loc, target=target, language=language) for loc in locations],
        ))
    return results


def scan_docs(report_path, root=REPO_ROOT, targets=KNOWN_TARGETS, languages=LANGUAGES):
    build_root = Path(report_path).resolve().parent / 'build'
    results, errors = [], []
    for language in languages:
        for target in targets:
            output = build_root / language / target / 'linkcheck'
            # Invalidate old completion markers before starting a new build.
            for name in ('output.json', 'locations.json'):
                path = output / name
                if path.exists():
                    path.unlink()
            command = ['build-docs', '-b', str(build_root), '-p', '1', '-j', '1',
                       '-t', target, '-l', language, 'linkcheck']
            try:
                completed = subprocess.run(command, cwd=str(Path(root) / 'docs'), check=False)
                records = sphinx_results(output, language, target)
                if completed.returncode not in (0, 1):
                    raise ValueError('build-docs exited {}'.format(completed.returncode))
                results.extend(records)
            except (OSError, ValueError, KeyError, TypeError) as error:
                errors.append('{}/{}: {}'.format(language, target, error))
            # Always continue; one target's failure must not hide the rest of the docs.
    results = merge_results(results)
    # Sphinx may use HEAD and does not reliably preserve HTTP error codes in JSON.
    # Establish the first GET observation for any failed/inconclusive URL.
    probes = check_web_urls(r['url'] for r in results if r['status'] == 'inconclusive')
    for result in results:
        if result['url'] in probes:
            result.update(probes[result['url']])
    write_report(report_path, results, errors)
    print('Documentation scan: {} URLs, {} missing candidates, {} scan errors'.format(
        len(results), sum(r['status'] == 'missing' for r in results), len(errors)))
    return 2 if errors else int(any(r['status'] == 'missing' for r in results))


def read_scan_results(readme_path, docs_path):
    # GitLab dependencies supply both reports from this pipeline. Validate them
    # once here, before probing links or allowing any notification.
    reports = [read_report(readme_path), read_report(docs_path)]
    for report in reports:
        age = (datetime.now(timezone.utc) - datetime.fromisoformat(report['checked_at'])).total_seconds()
        if age < 1800:
            raise ValueError('Confirmation must be at least 30 minutes after both scans')
    return merge_results(r for report in reports for r in report['results'])


def confirm(candidates, root=REPO_ROOT):
    """Recheck new failures and links tracked by open issues after the scan delay."""
    probes = check_web_urls(r['url'] for r in candidates if r['kind'] == 'web')
    results = []
    for candidate in candidates:
        if candidate['kind'] == 'web':
            if candidate['status'] == 'missing' and candidate['code'] not in MISSING_CODES:
                raise ValueError('Missing candidate has no 404/410 evidence')
            current = probes[candidate['url']]
        else:
            current = check_local_link(root, candidate['locations'][0]['file'], candidate['url'])
        results.append(dict(current, locations=candidate['locations'],
                            first_observation={k: v for k, v in candidate.items() if k != 'locations'}))
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True)
    args = parser.parse_args()
    return scan_docs(args.report)


if __name__ == '__main__':
    sys.exit(main())
