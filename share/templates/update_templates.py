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

# Re-saves the templates and style files in the current version of MuseScore Studio. See README.md.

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
STYLES_DIR = TEMPLATES_DIR.parent / 'styles'
ENGRAVING_DIR = TEMPLATES_DIR.parents[1] / 'src' / 'engraving'
STYLE_FILE = 'score_style.mss'
UNNEEDED_FILES = ['audiosettings.json', 'automation.json', 'viewsettings.json', 'Thumbnails/thumbnail.png']

# The defaults of these depend on the user's region, so they aren't compared
PAGE_STYLES = {'pageWidth', 'pageHeight', 'pagePrintableWidth'}

# Style files leave the page as it is, unless deviations.json lists these
PAGE_SETUP_STYLES = PAGE_STYLES | {'pageEvenLeftMargin', 'pageOddLeftMargin', 'pageEvenTopMargin', 'pageEvenBottomMargin',
                                   'pageOddTopMargin', 'pageOddBottomMargin', 'pageTwosided'}

# The code that defines, reads and converts styles also mentions the ones that no longer have an effect
STYLE_HANDLING = ['compat', 'rw', 'style/style.cpp', 'style/styledef.cpp', 'tests']


def read_deviations():
    """Returns the wanted styles of each template and of each style file."""
    templates = {}
    style_files = {}
    with open(TEMPLATES_DIR / 'deviations.json', encoding='utf-8') as f:
        for group in json.load(f)['style']:
            for template in group.get('templates', []):
                templates.setdefault(template, set()).update(group['styles'])
            for style_file in group.get('styleFiles', []):
                style_files.setdefault(style_file, set()).update(group['styles'])
    return templates, style_files


def unused_styles(styles):
    """Returns the styles that aren't found in the engraving code, so are probably unused."""
    ignored = [ENGRAVING_DIR / path for path in STYLE_HANDLING]
    used = set()
    for path in ENGRAVING_DIR.rglob('*'):
        if path.suffix in {'.cpp', '.h'} and not any(path.is_relative_to(other) for other in ignored):
            used.update(re.findall(r'\bSid::(\w+)', path.read_text(encoding='utf-8')))
    return sorted(styles - used)


def save(mscore, source, target, *options):
    target.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run([mscore, '--template-mode', *options, '-o', str(target), str(source)], timeout=120,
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


def complete_style(path, default_path, wanted):
    """Keep the wanted styles and add the defaults of all others, except the page setup."""
    lines = {}
    for line in path.read_text(encoding='utf-8').splitlines(keepends=True):
        tag = re.match(r'\s*<(\w+)', line)
        if tag:
            lines[tag.group(1)] = line

    result = []
    for line in default_path.read_text(encoding='utf-8').splitlines(keepends=True):
        tag = re.match(r'\s*<(\w+)', line)
        if tag and tag.group(1) in wanted:
            result.append(lines[tag.group(1)])
        elif not tag or tag.group(1) not in PAGE_SETUP_STYLES:
            result.append(line)
    path.write_text(''.join(result), encoding='utf-8')


def compare_styles(path, defaults, wanted):
    styles = read_styles(path)
    differing = {tag for tag, value in styles.items() if value != defaults.get(tag)} - PAGE_STYLES
    warnings = [f'{tag} is reset to its default: it is not in deviations.json' for tag in sorted(differing - wanted)]
    warnings += [f'{tag} equals its default: remove it from deviations.json'
                 for tag in sorted(wanted - differing - PAGE_STYLES)]
    return warnings


def remove_files(folder, files):
    for file in files:
        (folder / file).unlink(missing_ok=True)
    shutil.rmtree(folder / 'Thumbnails', ignore_errors=True)


def update_template(mscore, template, work_dir, defaults, wanted):
    """Save and trim a copy of the template. Returns the copy, the files it doesn't need and any warnings."""
    copy = work_dir / template.parent.name / template.name
    save(mscore, template / f'{template.name}.mscx', copy / f'{template.name}.mscx')

    warnings = compare_styles(copy / STYLE_FILE, defaults, wanted)
    trim_style(copy / STYLE_FILE, wanted)

    # A template without styles of its own doesn't need a style file
    unneeded = UNNEEDED_FILES if wanted else UNNEEDED_FILES + [STYLE_FILE]
    remove_files(copy, unneeded)
    container = copy / 'META-INF' / 'container.xml'
    lines = container.read_text(encoding='utf-8').splitlines(keepends=True)
    container.write_text(''.join(line for line in lines if not any(file in line for file in unneeded)), encoding='utf-8')
    return copy, unneeded, warnings


def update_style_file(mscore, style_file, bare, default_path, work_dir, defaults, wanted):
    """Load the style file in a score without styles, then save all styles. Returns the copy and any warnings."""
    target = work_dir / style_file / 'score.mscx'
    save(mscore, bare, target, '--style', str(STYLES_DIR / style_file))
    copy = target.parent / STYLE_FILE
    warnings = compare_styles(copy, defaults, wanted)
    complete_style(copy, default_path, wanted)
    return copy, warnings


def main():
    parser = argparse.ArgumentParser(description='Re-save the templates and style files in the current version of MuseScore Studio.')
    parser.add_argument('mscore', help='MuseScore Studio executable to save with')
    parser.add_argument('names', nargs='*', help='only update these, e.g. 01-Treble_Clef or MuseJazz.mss')
    args = parser.parse_args()

    all_templates = [path.parent for path in sorted(TEMPLATES_DIR.glob('*/*/*.mscx'))]
    template_styles, file_styles = read_deviations()
    unknown = set(template_styles) - {template.name for template in all_templates}
    unknown |= {style_file for style_file in file_styles if not (STYLES_DIR / style_file).exists()}
    unknown |= set(args.names) - {template.name for template in all_templates} - set(file_styles)
    if unknown:
        sys.exit('No such template or style file: ' + ', '.join(sorted(unknown)))
    templates = [template for template in all_templates if not args.names or template.name in args.names]
    style_files = [style_file for style_file in file_styles if not args.names or style_file in args.names]

    with tempfile.TemporaryDirectory() as temp:
        # A score without a style file is saved with the default styles
        bare = Path(temp) / 'bare' / 'bare.mscx'
        bare.parent.mkdir()
        shutil.copy(all_templates[0] / f'{all_templates[0].name}.mscx', bare)
        default = Path(temp) / 'default' / 'default.mscx'
        save(args.mscore, bare, default)
        defaults = read_styles(default.parent / STYLE_FILE)

        saved_templates = []
        for template in templates:
            print(f'Saving {template.name}')
            saved_templates.append(update_template(args.mscore, template, Path(temp) / 'saved', defaults,
                                                   template_styles.get(template.name, set())))

        saved_style_files = []
        for style_file in style_files:
            print(f'Saving {style_file}')
            saved_style_files.append(update_style_file(args.mscore, style_file, bare, default.parent / STYLE_FILE,
                                                       Path(temp) / 'styles', defaults, file_styles[style_file]))

        # Only replace the files once all of them have been saved
        for template, (copy, unneeded, warnings) in zip(templates, saved_templates):
            shutil.copytree(copy, template, dirs_exist_ok=True)
            remove_files(template, unneeded)
            for warning in warnings:
                print(f'{template.name}: {warning}')

        for style_file, (copy, warnings) in zip(style_files, saved_style_files):
            shutil.copyfile(copy, STYLES_DIR / style_file)
            for warning in warnings:
                print(f'{style_file}: {warning}')

    for style in unused_styles(set().union(*template_styles.values(), *file_styles.values())):
        print(f'{style} seems to be unused: check the code, and remove it from deviations.json if so')

    print(f'{len(templates)} templates and {len(style_files)} style files updated')


if __name__ == '__main__':
    main()
