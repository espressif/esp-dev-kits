# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
# SPDX-License-Identifier: Apache-2.0

"""Recheck links and synchronize documentation-owner issues in GitLab."""

import argparse
import hashlib
import json
import os
import re
import sys
from pathlib import Path
from urllib.error import HTTPError
from urllib.parse import quote, urlencode
from urllib.request import HTTPRedirectHandler, Request, build_opener

import yaml

# Reuse the documentation target mapping maintained by the CI selector.
sys.path.append(str(Path(__file__).resolve().parents[1] / 'ci'))

from linkcheck_monitor import confirm, read_scan_results
from linkcheck_report import result_key, write_report
from select_doc_targets import TOP_LEVEL_RST, targets_for_file

WIKI_DATA = 'docs/en/yaml_data/'
MARKER = 'esp-dev-kits-linkcheck:v1:'


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None  # Never forward a GitLab token through an HTTP redirect.


class GitLab:
    def __init__(self, api_url, token, *, job_token=False):
        if not api_url.startswith('https://') or not token:
            raise ValueError('An HTTPS CI_API_V4_URL and GitLab API token are required')
        self.api_url = api_url.rstrip('/')
        self.token = token
        self.token_header = 'JOB-TOKEN' if job_token else 'PRIVATE-TOKEN'
        self.opener = build_opener(NoRedirect())

    def request(self, method, path, data=None, params=None, raw=False):
        url = self.api_url + '/' + path.lstrip('/')
        if params:
            url += '?' + urlencode(params)
        body = None if data is None else json.dumps(data).encode('utf-8')
        request = Request(url, data=body, method=method,
                          headers={self.token_header: self.token, 'Content-Type': 'application/json'})
        try:
            with self.opener.open(request, timeout=60) as response:
                text = response.read().decode('utf-8')
        except HTTPError as error:
            # Do not echo credentials, API responses, or request bodies in CI logs.
            message = 'GitLab {} {} returned HTTP {}'.format(method, path, error.code)
            if self.token_header == 'JOB-TOKEN' and error.code in (401, 403, 404):
                message += (
                    '. Cannot read doc-team-wiki with CI_JOB_TOKEN.'
                )
            if error.fp is not None:
                error.close()
            raise RuntimeError(message) from None
        return text if raw else json.loads(text)

    def items(self, path, **params):
        page = 1
        while True:
            batch = self.request('GET', path, params=dict(params, per_page=100, page=page))
            if not isinstance(batch, list):
                raise ValueError('Expected a GitLab list for {}'.format(path))
            yield from batch
            if len(batch) < 100:
                break
            page += 1


def load_wiki(api=None, local_path=None):
    if local_path:
        folder = Path(local_path) / WIKI_DATA
        return ({name: yaml.safe_load((folder / (name + '.yaml')).read_text(encoding='utf-8'))
                 for name in ('chip_owner', 'repo_owner')}, 'local checkout')
    project = quote('espressif/doc-team-wiki', safe='')
    commit = api.request('GET', 'projects/{}/repository/commits/master'.format(project))['id']
    data = {}
    for name in ('chip_owner', 'repo_owner'):
        path = 'projects/{}/repository/files/{}/raw'.format(project, quote(WIKI_DATA + name + '.yaml', safe=''))
        data[name] = yaml.safe_load(api.request('GET', path, params={'ref': commit}, raw=True))
    return data, commit


class WikiOwners:
    def __init__(self, data):
        self.chips = {}
        for row in data['chip_owner']['chips']['data']:
            owner = self.email(row['doc_owner'])
            for alias in re.findall(r'\bESP(?:32|64|8266|8684|8685|8686)(?:-[A-Z]\d+)?\b', row['chip_series'].upper()):
                target = alias.lower().replace('-', '')
                if target in self.chips and self.chips[target] != owner:
                    raise ValueError('Conflicting chip owners for {}'.format(target))
                self.chips[target] = owner
        rows = [row for row in data['repo_owner']['repos']['data'] if row['repo'] == 'esp-dev-kits']
        if len(rows) != 1:
            raise ValueError('Wiki must contain one esp-dev-kits repository owner')
        self.fallback = self.email(rows[0]['doc_owner'])

    @staticmethod
    def email(value):
        if not isinstance(value, str) or not re.fullmatch(r'[\w.+-]+@espressif\.com', value.strip(), re.I):
            raise ValueError('Wiki doc_owner must contain one Espressif email address')
        return value.strip().lower()

    def for_locations(self, locations):
        owners = set()
        for location in locations:
            source = location['file']
            targets = set() if TOP_LEVEL_RST.match(source) else targets_for_file(source)
            targets.discard('other')
            if not targets:
                owners.add(self.fallback)
            for target in targets:
                if target not in self.chips:
                    raise ValueError('No chip doc_owner in wiki for {}'.format(target))
                owners.add(self.chips[target])
        return sorted(owners)


def resolve_user(api, email):
    # Email search is exact, but non-admin bots can only search public emails.
    matches = list(api.items('users', search=email))
    matches = [user for user in matches if
               email in (user.get('email'), user.get('public_email')) or len(matches) == 1]
    if not matches:
        # Same corporate email-local-part convention used by doc-team-wiki.
        username = email.split('@')[0]
        matches = [user for user in api.items('users', username=username)
                   if user['username'].lower() == username.lower()]
    if not matches and os.environ.get('CI_PROJECT_ID'):
        # Some wiki owners use a shortened GitLab username and keep their
        # email private. Match the full corporate name against this project's
        # members, including inherited members, never against a fuzzy first name.
        def full_name(value):
            return re.sub(r'[\s._-]+', '', value).casefold()

        project = quote(os.environ['CI_PROJECT_ID'], safe='')
        matches = [user for user in api.items('projects/{}/members/all'.format(project))
                   if full_name(user.get('name', '')) == full_name(email.split('@')[0])]
    matches = [user for user in matches if user.get('state') == 'active']
    if len(matches) != 1:
        raise ValueError('Cannot uniquely resolve an active GitLab account for {}'.format(email))
    return matches[0]


def identity(result):
    return MARKER + hashlib.sha256(result_key(result).encode('utf-8')).hexdigest()


def open_linkcheck_issues(api):
    """Only manage open issues carrying the monitor's exact link marker."""
    project = quote(os.environ.get('CI_PROJECT_ID', ''), safe='')
    if not project:
        raise ValueError('CI_PROJECT_ID is required')
    issues = {}
    for issue in api.items('projects/{}/issues'.format(project), scope='all', state='opened',
                           search=MARKER, **{'in': 'description'}):
        match = re.search(r'<!-- (' + re.escape(MARKER) + r'[0-9a-f]{64}) -->',
                          issue.get('description') or '')
        if match and issue['state'] == 'opened':
            issues.setdefault(match.group(1), []).append(issue)
    return issues


def inline_code(value):
    return '`' + str(value).replace('`', '&#96;').replace('\n', ' ') + '`'


def reminder_comment(result, recipients):
    run_id = os.environ.get('CI_PIPELINE_ID') or os.environ.get('CI_PIPELINE_URL')
    marker = '<!-- {}reminder:{} -->'.format(MARKER, run_id) if run_id else ''
    comment = '{}\nLink is still broken: {}. Recheck: {} at {}.\n\n{} Please fix the link.\n\nPipeline: {}'.format(
        marker, inline_code(result['url']), inline_code(result['detail']), result['checked_at'],
        ' '.join('@' + user['username'] for user in recipients),
        os.environ.get('CI_PIPELINE_URL', '(local run)'))
    return marker, comment.strip()


def issue_description(result, users, wiki_revision):
    project_url = os.environ.get('CI_PROJECT_URL', '').rstrip('/')
    commit = os.environ.get('CI_COMMIT_SHA', 'master')
    lines = [
        '<!-- {} -->'.format(identity(result)),
        'Confirmed broken link: {}'.format(inline_code(result['url'])),
        '',
        'Documentation owners (from doc-team-wiki): ' + ' '.join('@' + u['username'] for u in users),
        '',
        'First check: {} at {}.'.format(inline_code(result['first_observation']['detail']),
                                       result['first_observation'].get('checked_at', 'scan time')),
        'Confirmation: {} at {}.'.format(inline_code(result['detail']), result['checked_at']),
        '',
        'Affected sources:',
        '',
    ]
    sources = sorted({(loc['file'], loc['line']) for loc in result['locations']})
    for source, line in sources:
        label = inline_code('{}:{}'.format(source, line))
        if project_url:
            link = '{}/-/blob/{}/{}#L{}'.format(project_url, quote(commit, safe=''), quote(source), max(1, line))
            lines.append('- [{}]({})'.format(label, link))
        else:
            lines.append('- ' + label)
    lines.extend(['', 'Pipeline: {}'.format(os.environ.get('CI_PIPELINE_URL', '(local dry run)')),
                  'Owner data revision: {}.'.format(inline_code(wiki_revision)), '',
                  'This issue is assigned to the wiki owners when created. '
                  'The scheduled link check keeps assignees in sync and closes this issue '
                  'when the link recovers or is no longer referenced in complete scans.'])
    return '\n'.join(lines)


def close_issue(api, issue, comment, dry_run=False):
    if dry_run:
        return dict(action='preview', users_verified=True,
                    description='Would close {}:\n{}'.format(issue['web_url'], comment))
    project = quote(os.environ['CI_PROJECT_ID'], safe='')
    path = 'projects/{}/issues/{}'.format(project, issue['iid'])
    api.request('POST', path + '/notes', {'body': comment})
    closed = api.request('PUT', path, {'state_event': 'close'})
    if closed.get('state') != 'closed':
        raise RuntimeError('GitLab did not close linkcheck issue {}'.format(issue['web_url']))
    return dict(action='closed', issue=issue['web_url'])


def close_removed_issues(observations, open_issues, api, dry_run=False):
    """Call only after both scan reports have passed completeness validation."""
    # Ignored and inconclusive links are still referenced and must stay open.
    observed = {identity(result) for result in observations}
    comment = ('The link is no longer referenced in the complete README and documentation scans. '
               'Closing automatically.\n\nPipeline: {}'.format(
                   os.environ.get('CI_PIPELINE_URL', '(local dry run)')))
    return [close_issue(api, issue, comment, dry_run)
            for marker, issues in open_issues.items() if marker not in observed
            for issue in issues]


def notify(results, owners, api, wiki_revision, open_issues, dry_run=False):
    project = quote(os.environ.get('CI_PROJECT_ID', ''), safe='')
    if not project and not dry_run:
        raise ValueError('CI_PROJECT_ID is required')
    users, prepared, actions = {}, [], []
    path = 'projects/{}/issues'.format(project)
    # Resolve all required owners before writing issues or closing recovered ones.
    for result in results:
        existing = open_issues.get(identity(result), [])
        if result['status'] == 'ok':
            if existing:
                prepared.append((result, [], [], existing))
            continue
        if result['status'] != 'missing':
            continue  # An inconclusive response is not evidence of recovery.
        addresses = owners.for_locations(result['locations'])
        for email in addresses:
            if email not in users:
                if dry_run and api is None:
                    users[email] = {'username': email.split('@')[0], 'unverified': True}
                else:
                    users[email] = resolve_user(api, email)
        prepared.append((result, [users[email] for email in addresses], addresses, existing))
    for result, recipients, addresses, existing in prepared:
        if result['status'] == 'ok':
            comment = 'Link recovered: {}. Recheck: {} at {}. Closing automatically.\n\nPipeline: {}'.format(
                inline_code(result['url']), inline_code(result['detail']), result['checked_at'],
                os.environ.get('CI_PIPELINE_URL', '(local dry run)'))
            for issue in existing:
                actions.append(dict(close_issue(api, issue, comment, dry_run), url=result['url']))
            continue
        description = issue_description(result, recipients, wiki_revision)
        action = dict(url=result['url'], owners=addresses, mentions=[u['username'] for u in recipients])
        assignee_ids = sorted({user['id'] for user in recipients}) if api else []
        for issue in existing or [None]:
            new_issue = issue is None
            if new_issue or set(assignee_ids) != {user['id'] for user in issue.get('assignees', [])}:
                if dry_run:
                    preview = ('Would create an issue assigned to the wiki owners.\n\n' if new_issue else
                               'Would update assignees of {}.\n\n'.format(issue['web_url']))
                    actions.append(dict(action, action='preview', description=preview + description,
                                        users_verified=api is not None))
                else:
                    if new_issue:
                        # Assign in the creation request, before any later scheduled run.
                        issue = api.request('POST', path, {
                            'title': ('Broken documentation link: ' + result['url'].replace('\n', ' '))[:240],
                            'description': description,
                            'assignee_ids': assignee_ids,
                        })
                    else:
                        issue = api.request('PUT', '{}/{}'.format(path, issue['iid']), {'assignee_ids': assignee_ids})
                    if set(assignee_ids) != {user['id'] for user in issue.get('assignees', [])}:
                        raise RuntimeError('GitLab did not assign the current wiki owners to issue {}. '
                                           'Check assignee access, token permissions, and multiple-assignee support.'
                                           .format(issue['web_url']))
                    actions.append(dict(action, action='created' if new_issue else 'assigned', issue=issue['web_url']))
            if new_issue:
                continue

            # Existing issues are reminded in the same run after assignees are synchronized.
            marker, comment = reminder_comment(result, recipients)
            notes_path = '{}/{}/notes'.format(path, issue['iid'])
            if marker and any(marker in (note.get('body') or '') for note in api.items(notes_path)):
                actions.append(dict(action, action='unchanged', issue=issue['web_url']))
            elif dry_run:
                actions.append(dict(action, action='preview', users_verified=True,
                                    description='Would remind owners of {}:\n{}'.format(issue['web_url'], comment)))
            else:
                api.request('POST', notes_path, {'body': comment})
                actions.append(dict(action, action='reminded', issue=issue['web_url']))
    return actions


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--readme-report', required=True)
    parser.add_argument('--docs-report', required=True)
    parser.add_argument('--report', required=True, help='Save recheck results and any errors')
    parser.add_argument('--wiki-path', help='Use an existing doc-team-wiki checkout (local previews)')
    parser.add_argument('--dry-run', action='store_true', help='Write issue previews without sending notifications')
    args = parser.parse_args()
    results, actions, errors = [], [], []
    try:
        observations = read_scan_results(args.readme_report, args.docs_report)
        api_url = os.environ.get('CI_API_V4_URL', '')
        token = os.environ.get('LINKCHECK_GITLAB_TOKEN', '')
        api = GitLab(api_url, token) if token else None
        if api is None and not args.dry_run:
            raise ValueError('LINKCHECK_GITLAB_TOKEN is required to synchronize linkcheck issues')
        open_issues = open_linkcheck_issues(api) if api else {}
        candidates = [result for result in observations if result['status'] == 'missing' or
                      (result['status'] != 'ignored' and identity(result) in open_issues)]
        results = confirm(candidates)
        missing = [r for r in results if r['status'] == 'missing']
        owners, revision = None, None
        if missing:
            wiki_api = None
            if not args.wiki_path:
                job_token = os.environ.get('CI_JOB_TOKEN', '')
                if not job_token:
                    raise ValueError('CI_JOB_TOKEN is required to read doc-team-wiki in CI; '
                                     'use --wiki-path for a local checkout')
                wiki_api = GitLab(api_url, job_token, job_token=True)
            data, revision = load_wiki(wiki_api, args.wiki_path)
            owners = WikiOwners(data)
        actions = notify(results, owners, api, revision, open_issues, args.dry_run)
        actions.extend(close_removed_issues(observations, open_issues, api, args.dry_run))
    except Exception as error:
        errors.append('{}: {}'.format(type(error).__name__, error))
    write_report(args.report, results, errors)
    for action in actions:
        if action['action'] == 'preview' and not action['users_verified']:
            print('Offline preview: GitLab usernames are unverified.')
        print(action['description'] if action['action'] == 'preview' else
              '{}: {}'.format(action['action'], action['issue']))
    for error in errors:
        print(error, file=sys.stderr)
    return 2 if errors else 0


if __name__ == '__main__':
    sys.exit(main())
