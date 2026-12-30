# Templates

Each template is an unpacked score: the `.mscx` file, `META-INF/container.xml`
and, if the template has styles of its own, `score_style.mss`. The New Score
dialog shows the templates listed in [`categories.json`].

## Styles

A template only stores the styles that differ from the defaults on purpose.
All other styles come from the user's default style, or else from the built-in
defaults, so changes to the defaults reach the templates automatically.

Each of these differences has a reason in [`deviations.json`]. The unit tests
([`templates_tests.cpp`]) fail if a template stores a style without a reason.

The style files in [`share/styles`] are listed under `styleFiles` in
[`deviations.json`]. Unlike the templates, they store all styles, just like style
files saved in MuseScore Studio, so that nothing is left of a style that was
loaded before. Only the page size and margins are left out, unless
[`deviations.json`] lists them, because they depend on the user's paper. The jazz
templates and `MuseJazz.mss` share their styles, so change them together.

## Editing a template

1. Open the template's `.mscx` file in MuseScore Studio, make the changes and
   save.
2. If you changed a style, add it to [`deviations.json`] with the reason. Remove
   the entry if the template now uses the default.
3. Run the Python script [`update_templates.py`] for the template (see below).
4. Commit the changes and submit them in a PR (pull request).

## Updating the templates

Run the script before each release, and whenever the version of the file format
changes:

```bash
python3 update_templates.py /path/to/mscore
```

This also updates the style files, and sets all styles that aren't in
[`deviations.json`] to the current defaults. Add names to only update those templates or
style files, e.g. `01-Treble_Clef` or `MuseJazz.mss`.

Make sure that no default style is set in MuseScore Studio's preferences, because
the script compares the templates with the default style.

The script saves each template with the given version of MuseScore Studio, removes
the styles that aren't in [`deviations.json`], and lists the ones that differed
from the default. It also removes files that templates don't need, such as
`audiosettings.json`, which would make new scores ignore the user's default sound
profile.

The script also searches the code for the styles in [`deviations.json`], and lists
any that seem to be unused, as these no longer have an effect. If that's right,
remove them from [`deviations.json`] and run the script again.

[`categories.json`]: categories.json
[`deviations.json`]: deviations.json
[`share/styles`]: ../styles
[`update_templates.py`]: update_templates.py
[`templates_tests.cpp`]: /src/engraving/tests/templates_tests.cpp
