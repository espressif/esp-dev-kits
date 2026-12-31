#!/usr/bin/env python
#
# Checks that all links in the readme markdown files are valid
#
# SPDX-FileCopyrightText: 2020-2026 Espressif Systems (Shanghai) CO LTD
# SPDX-License-Identifier: Apache-2.0
#

import argparse
import concurrent.futures
import os
import os.path
import re
import sys
import urllib.error
import urllib.request
from collections import defaultdict, namedtuple
from pathlib import Path
from urllib.parse import urldefrag, urlsplit

EXCLUDE_FOLDERS = [".git",
                   "examples/esp32-s2-touch-devkit-1",
                   "examples/esp32-s2-hmi-devkit-1"]

INCLUDE_DOCS_LIST = ["README_CN.md",
                     "README.md"]

EXCLUDE_DOCS_LIST = []

# The apple apps links are not accessible from the company network for some reason
EXCLUDE_URL_LIST = ["https://docs.lvgl.io/master/porting/display.html?", "https://www.espressif.com/zh-hans/contact-us/sales-questions", "https://www.espressif.com/en/products/devkits", "https://www.espressif.com/zh-hans/products/devkits", "http://www.espressif.com/en/company/contact/pre-sale-questions-crm", "https://www.freetype.org/freetype2/docs/tutorial/step1.html"]

Link = namedtuple('Link', ['file', 'url', 'line'])
Link.__new__.__defaults__ = (0,)


class ReadmeLinkError(Exception):
    def __init__(self, file, url):
        self.file = file
        self.url = url


class RelativeLinkError(ReadmeLinkError):
    def __str__(self):
        return 'Relative link error, file - {} not found, linked from {}'.format(self.url, self.file)


class UrlLinkError(ReadmeLinkError):
    def __init__(self, file, url, error_code):
        self.error_code = error_code
        super().__init__(file, url)

    def __str__(self):
        files = [str(f) for f in self.file]
        return 'URL error, url - {} in files - {} is not accessible, request returned {}'.format(self.url, ', '.join(files), self.error_code)


# we do not want a failed test just due to bad network conditions, for non 404 errors we simply print a warning
def check_url(url, files, timeout):
    try:
        with urllib.request.urlopen(url, timeout=timeout):
            return
    except urllib.error.HTTPError as e:
        if e.code == 404:
            raise UrlLinkError(files, url, str(e))
        else:
            print('Unable to access {}, err = {}'.format(url, str(e)))
    except Exception as e:
        print('Unable to access {}, err = {}'.format(url, str(e)))


def check_web_links(web_links):

    with concurrent.futures.ThreadPoolExecutor(max_workers=10) as executor:
        errors = []
        future_to_url = {executor.submit(check_url, url, files, timeout=30): (url, files) for url, files in web_links.items()}
        for future in concurrent.futures.as_completed(future_to_url):
            try:
                future.result()
            except UrlLinkError as e:
                errors.append(e)

        return errors


def check_file_links(file_links):
    errors = []

    for link in file_links:
        link_path = link.file.parent / link.url

        if not Path.exists(link_path):
            errors.append(RelativeLinkError(link.file, link.url))

    print('Found {} errors with relative links'.format(len(errors)))
    return errors


def get_folder_md_links(folder, root=None):
    root = Path(root or os.getenv('DEV_KITS_PATH') or '.')
    links = []

    for path in (root / folder).rglob('*.md'):
        relative = path.relative_to(root).as_posix()
        if any(relative == excluded or relative.startswith(excluded + '/') for excluded in EXCLUDE_FOLDERS):
            continue
        if any([path.match(exclude_doc) for exclude_doc in EXCLUDE_DOCS_LIST]):
            print('{} - excluded'.format(path))
            continue
        links.extend(get_file_md_links(path))

    return links

def get_file_md_links(file):
    MD_LINK_RE = r'\[.+?\]\((.+?)(#.+)?\)'

    path = Path(file)
    links = []

    with path.open(encoding='utf8') as f:
        content = f.read()

    for match in re.finditer(MD_LINK_RE, content):
        link = Link(path, match.group(1).lstrip(), content.count('\n', 0, match.start()) + 1)
        # Ignore "local" links
        if not link.url.startswith('#'):
            links.append(link)

    return links


def write_scheduled_report(report_path):
    sys.path.append(str(Path(__file__).resolve().parents[1] / 'linkcheck'))
    from linkcheck_report import check_local_link, check_web_urls, merge_results, write_report

    root = Path(os.getenv('DEV_KITS_PATH') or '.').resolve()
    links, results, errors = [], [], []
    try:
        for folder in sorted(root.iterdir()):
            # CI scans a clean checkout. Do not scan generated output or hidden tooling.
            if folder.is_dir() and not folder.name.startswith('.') and folder.name != 'linkcheck-reports':
                links.extend(get_folder_md_links(folder.name, root))
        for name in INCLUDE_DOCS_LIST:
            links.extend(get_file_md_links(root / name))
        web = defaultdict(list)
        for link in links:
            source = link.file.relative_to(root).as_posix()
            location = {'file': source, 'line': link.line}
            scheme = urlsplit(link.url).scheme.lower()
            if scheme in ('http', 'https'):
                url = urldefrag(link.url)[0]
                if url in EXCLUDE_URL_LIST:
                    # Keep ignored links visible so they are not mistaken for removed links.
                    results.append(dict(kind='web', url=url, status='ignored', code=None,
                                        detail='Excluded by README linkcheck configuration',
                                        locations=[location]))
                else:
                    web[url].append(location)
            elif not scheme and not link.url.startswith('//'):
                result = check_local_link(root, source, link.url)
                result['locations'] = [location]
                results.append(result)
        for url, result in check_web_urls(web).items():
            result['locations'] = web[url]
            results.append(result)
    except Exception as error:
        errors.append('{}: {}'.format(type(error).__name__, error))
    results = merge_results(results)
    write_report(report_path, results, errors)
    print('Scheduled README scan: {} results, {} missing candidates, {} scan errors'.format(
        len(results), sum(result['status'] == 'missing' for result in results), len(errors)))
    return 2 if errors else int(any(result['status'] == 'missing' for result in results))


def check_readme_links(args):
    if getattr(args, 'report', None):
        return write_scheduled_report(args.report)
    dir_path = './'
    # Get all entries
    entries = os.listdir(dir_path)
    # Filter entries to only include folders
    folders = [entry for entry in entries if os.path.isdir(os.path.join(dir_path, entry))]

    links = []
    for folder in folders:
        if folder in EXCLUDE_FOLDERS:
            print('{} - excluded'.format(folder))
            continue
        links.extend(get_folder_md_links(folder))

    for file in INCLUDE_DOCS_LIST:
        print('{} - included'.format(file))
        links.extend(get_file_md_links(file))

    print('Found {} links'.format(len(links)))

    errors = []

    web_links = defaultdict(list)
    file_links = []

    # Sort links into file and web links
    for link in links:
        if link.url.startswith('http'):
                web_links[link.url].append(link.file)
        else:
            file_links.append(link)

    for url in EXCLUDE_URL_LIST:
        if url in web_links:
            del web_links[url]

    errors.extend(check_file_links(file_links))

    if not args.skip_weburl:
        errors.extend(check_web_links(web_links))

    print('Found {} errors:'.format(len(errors)))
    for e in errors:
        print(e)

    return 1 if len(errors) > 0 else 0


if __name__ == '__main__':

    parser = argparse.ArgumentParser(description='check_readme_links.py: Checks for dead links in example READMEs', prog='check_readme_links.py')
    parser.add_argument('--skip-weburl', '-w', action='store_true', help='Skip checking of web URLs, only check links to local files')
    parser.add_argument('--report', help='Write a complete JSON report for the scheduled monitor (includes web URLs)')
    args = parser.parse_args()
    if args.report and args.skip_weburl:
        parser.error('--report requires web checks; do not combine it with --skip-weburl')

    sys.exit(check_readme_links(args))
