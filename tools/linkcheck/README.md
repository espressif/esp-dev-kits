# Scheduled link checks

The scheduled pipeline checks README and Sphinx documentation links, rechecks failures after 30 minutes, and tracks fixes through GitLab issues assigned to the documentation owners in doc-team-wiki.

## Schedule and credentials

Create an active GitLab **Pipeline schedule** with these settings:

- Target branch: `master`
- Schedule variable: `LINKCHECK_SCHEDULE=1`, set only on this schedule
- Interval: for example, every Monday at 09:00 (Beijing time)

Set the project CI/CD variable `LINKCHECK_GITLAB_TOKEN` to a **project access token** with the `Reporter` role and `api` scope. Mark it **Masked** and, when targeting protected `master`, **Protected**. This token manages issues and resolves GitLab users.

Wiki access uses the automatic `CI_JOB_TOKEN`. In **doc-team-wiki > Settings > CI/CD > Job token permissions**, allow `ae_group/esp-dev-kits`. The schedule owner (or the user starting a manual run) needs wiki read access and permission to run the target branch. No separate wiki token is required.

## Workflow

The jobs are defined in `.gitlab/ci/linkcheck.yml` and run only for schedules with `LINKCHECK_SCHEDULE=1`. Normal push and merge request pipelines keep their existing checks.

| Job | When | What it does |
| --- | --- | --- |
| `check_readme_links` | Initial scan, in parallel with the documentation scan | Checks repository Markdown files, including READMEs, and saves `readme.json`. |
| `check_doc_links` | Initial scan, in parallel with the README scan | Checks all documentation targets and both languages. Saves `docs.json` with all source locations, including `.inc` files. |
| `confirm_and_notify_links` | 30 minutes after the initial jobs finish | Validates both reports, rechecks new failures and links tracked by open issues, then synchronizes issues and closes issues for links no longer referenced. Saves `confirmed.json`. |

Existing issues are matched by their linkcheck marker and must have `state=opened` in the current project. Their links are rechecked even if the initial scan succeeded, provided the links are still observed and not ignored.

### Issue handling

| Check result | Issue state | Action |
| --- | --- | --- |
| HTTP 404/410 in both checks, or a repository file missing in both checks | No matching open issue | Create an issue with the affected source locations and wiki owners as assignees in the same request; mention the owners in the description. |
| Link still missing on a later scheduled run | Open | Synchronize assignees with the current wiki owners if needed, then post a reminder in the same run mentioning the owners, with the URL, check result, check time, and pipeline link. |
| Successful HTTP response or restored local file on recheck | Open | Post a recovery comment and close the issue. |
| HTTP 401/403/429, server error, timeout, or another inconclusive result | Any | Do not create, remind, or close an issue based on that result. |
| Link is absent from both complete scan reports | Open | Post a comment that the link is no longer referenced and close the issue. This covers deleted links and links replaced with a different URL. |
| Link is ignored | Open | Keep the issue open. Ignored links remain in the reports and are not treated as removed. |
| Either scan report is incomplete or invalid | Any | Stop issue synchronization and fail the confirmation job. |
| Link fails both checks again after an earlier issue was closed | Closed; no matching open issue | Create a new issue; leave the old issue closed. |

Each pipeline posts at most one reminder per issue. Retrying the job skips its existing reminder, even if assignees need another update; a later scheduled pipeline can remind the owners again. Assignment must succeed before a reminder is posted. Newly created issues already mention and assign the owners and do not receive an extra reminder in that run. Issue updates are serialized across overlapping pipelines.

### Owner lookup

Owners come from `chip_owner.yaml` in `espressif/doc-team-wiki` on `master`. Shared or unrecognized paths use the esp-dev-kits documentation owner in `repo_owner.yaml`. Both files are read at the same commit. Owners are resolved before issue creation, and the creation response is checked to confirm assignment; failures make the job fail. A link affecting multiple owners is assigned to all of them; multiple assignees require GitLab Premium or Ultimate.

### Confirmation job result

| Exit code | Meaning |
| --- | --- |
| `0` | Synchronization completed, even if broken-link issues remain open. |
| `2` | Report validation, scanning, authentication, owner resolution, or an issue operation failed. |

The confirmation report is uploaded even when the job fails. Incomplete reports stop issue synchronization.

## Local preview

Run `tools/linkcheck/linkcheck_notify.py` with the two scan reports and `--dry-run` to preview issue actions without writing to GitLab. A project token enables lookup of existing issues and GitLab accounts. For an offline preview, also pass `--wiki-path /path/to/doc-team-wiki`; account IDs and existing issues cannot be verified offline.
