# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
# SPDX-License-Identifier: Apache-2.0

"""Keep all source locations (including .inc files) for scheduled link reports.

Sphinx's output.json keeps only the first occurrence of each URL. This sidecar
also serves as a completion marker, so a partial build cannot look healthy.
"""

import json
from pathlib import Path

from docutils import nodes
from sphinx.util.nodes import get_node_line, get_node_source


def collect_locations(app, doctree, docname):
    if app.builder.name != 'linkcheck':
        return
    root = Path(app.config.linkcheck_source_root).resolve()
    locations = app.builder.__dict__.setdefault('_linkcheck_locations', {})
    for node in doctree.findall(nodes.Element):
        uri = None
        if isinstance(node, nodes.reference):
            uri = node.get('refuri')
        elif isinstance(node, nodes.image):
            uri = node.get('candidates', {}).get('?')
        elif isinstance(node, nodes.raw):
            uri = node.get('source')
        if not uri:
            continue
        try:
            source = Path(get_node_source(node)).resolve().relative_to(root).as_posix()
        except (ValueError, TypeError):
            source = Path(app.env.doc2path(docname)).resolve().relative_to(root).as_posix()
        try:
            line = get_node_line(node) or 0
        except ValueError:
            line = 0
        locations.setdefault(uri, []).append({'file': source, 'line': max(0, line)})


def write_locations(app, exception):
    if app.builder.name != 'linkcheck':
        return
    output = Path(app.outdir)
    if exception is None and (output / 'output.json').is_file():
        report = {'complete': True, 'locations': getattr(app.builder, '_linkcheck_locations', {})}
        (output / 'locations.json').write_text(json.dumps(report, ensure_ascii=False), encoding='utf-8')


def setup(app):
    app.add_config_value('linkcheck_source_root', str(Path(__file__).resolve().parent.parent), 'env')
    app.connect('doctree-resolved', collect_locations)
    app.connect('build-finished', write_locations)
    # The scheduled collector explicitly uses -j 1 so all locations stay in one process.
    return {'parallel_read_safe': True, 'parallel_write_safe': True}
