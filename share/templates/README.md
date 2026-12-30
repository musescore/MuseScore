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

Add the names of templates to only update those, e.g. `01-Treble_Clef`.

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
[`update_templates.py`]: update_templates.py
[`templates_tests.cpp`]: /src/engraving/tests/templates_tests.cpp
