#!/usr/bin/env python3

# SPDX-License-Identifier: GPL-3.0-only
# MuseScore-Studio-CLA-applies
#
# MuseScore Studio
# Music Composition & Notation
#
# Copyright (C) 2026 MuseScore Limited and others
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License version 3 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

# Re-saves the templates in the current version of MuseScore Studio. See README.md.

import argparse
import json
import re
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

TEMPLATES_DIR = Path(__file__).resolve().parent
ENGRAVING_DIR = TEMPLATES_DIR.parents[1] / 'src' / 'engraving'
STYLE_FILE = 'score_style.mss'
UNNEEDED_FILES = ['audiosettings.json', 'automation.json', 'viewsettings.json', 'Thumbnails/thumbnail.png']

# These depend on the user's region, so they never belong in a template
PAGE_STYLES = {'pageWidth', 'pageHeight', 'pagePrintableWidth'}

# The code that defines, reads and converts styles also mentions the ones that no longer have an effect
STYLE_HANDLING = ['compat', 'rw', 'style/style.cpp', 'style/styledef.cpp', 'tests']


def read_deviations():
    deviations = {}
    with open(TEMPLATES_DIR / 'deviations.json', encoding='utf-8') as f:
        for group in json.load(f)['style']:
            for template in group['templates']:
                deviations.setdefault(template, set()).update(group['styles'])
    return deviations


def unused_styles(styles):
    """Returns the styles that aren't found in the engraving code, so are probably unused."""
    ignored = [ENGRAVING_DIR / path for path in STYLE_HANDLING]
    used = set()
    for path in ENGRAVING_DIR.rglob('*'):
        if path.suffix in {'.cpp', '.h'} and not any(path.is_relative_to(other) for other in ignored):
            used.update(re.findall(r'\bSid::(\w+)', path.read_text(encoding='utf-8')))
    return sorted(styles - used)


def save(mscore, source, target):
    target.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run([mscore, '--template-mode', '-o', str(target), str(source)], timeout=120,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if not target.exists() or not (target.parent / STYLE_FILE).exists():
        raise RuntimeError(f'{source.name} was not saved')


def number(text):
    try:
        return round(float(text), 6)
    except (TypeError, ValueError):
        return (text or '').strip()


def read_styles(path):
    styles = {}
    for element in ET.parse(path).getroot().find('Style'):
        attributes = {name: number(value) for name, value in element.attrib.items()}
        styles[element.tag] = (number(element.text), attributes, [ET.tostring(child) for child in element])
    return styles


def trim_style(path, wanted):
    """Keep only the wanted styles. Each style is on a line of its own."""
    result = []
    in_style = False
    for line in path.read_text(encoding='utf-8').splitlines(keepends=True):
        if '</Style>' in line:
            in_style = False
        tag = re.match(r'\s*<(\w+)', line)
        if not in_style or (tag and tag.group(1) in wanted):
            result.append(line)
        if '<Style>' in line:
            in_style = True
    path.write_text(''.join(result), encoding='utf-8')


def remove_files(folder, files):
    for file in files:
        (folder / file).unlink(missing_ok=True)
    shutil.rmtree(folder / 'Thumbnails', ignore_errors=True)


def update(mscore, template, work_dir, defaults, wanted):
    """Save and trim a copy of the template. Returns the copy, the files it doesn't need and any warnings."""
    copy = work_dir / template.parent.name / template.name
    save(mscore, template / f'{template.name}.mscx', copy / f'{template.name}.mscx')

    styles = read_styles(copy / STYLE_FILE)
    differing = {tag for tag, value in styles.items() if value != defaults.get(tag)} - PAGE_STYLES
    warnings = [f'{tag} is reset to its default: it is not in deviations.json' for tag in sorted(differing - wanted)]
    warnings += [f'{tag} equals its default: remove it from deviations.json' for tag in sorted(wanted - differing)]
    trim_style(copy / STYLE_FILE, wanted)

    # A template without styles of its own doesn't need a style file
    unneeded = UNNEEDED_FILES if wanted else UNNEEDED_FILES + [STYLE_FILE]
    remove_files(copy, unneeded)
    container = copy / 'META-INF' / 'container.xml'
    lines = container.read_text(encoding='utf-8').splitlines(keepends=True)
    container.write_text(''.join(line for line in lines if not any(file in line for file in unneeded)), encoding='utf-8')
    return copy, unneeded, warnings


def main():
    parser = argparse.ArgumentParser(description='Re-save the templates in the current version of MuseScore Studio.')
    parser.add_argument('mscore', help='MuseScore Studio executable to save the templates with')
    parser.add_argument('templates', nargs='*', help='only update these templates, e.g. 01-Treble_Clef')
    args = parser.parse_args()

    all_templates = [path.parent for path in sorted(TEMPLATES_DIR.glob('*/*/*.mscx'))]
    deviations = read_deviations()
    unknown = (set(args.templates) | set(deviations)) - {template.name for template in all_templates}
    if unknown:
        sys.exit('No such template: ' + ', '.join(sorted(unknown)))
    templates = [template for template in all_templates if not args.templates or template.name in args.templates]

    with tempfile.TemporaryDirectory() as temp:
        # A score without a style file is saved with the default styles
        bare = Path(temp) / 'bare' / 'bare.mscx'
        bare.parent.mkdir()
        shutil.copy(all_templates[0] / f'{all_templates[0].name}.mscx', bare)
        default = Path(temp) / 'default' / 'default.mscx'
        save(args.mscore, bare, default)
        defaults = read_styles(default.parent / STYLE_FILE)

        results = []
        for template in templates:
            print(f'Saving {template.name}')
            results.append(update(args.mscore, template, Path(temp) / 'saved', defaults,
                                  deviations.get(template.name, set())))

        # Only replace the templates once all of them have been saved
        for template, (copy, unneeded, warnings) in zip(templates, results):
            shutil.copytree(copy, template, dirs_exist_ok=True)
            remove_files(template, unneeded)
            for warning in warnings:
                print(f'{template.name}: {warning}')

    for style in unused_styles(set().union(*deviations.values())):
        print(f'{style} seems to be unused: check the code, and remove it from deviations.json if so')

    print(f'{len(templates)} templates updated')


if __name__ == '__main__':
    main()
