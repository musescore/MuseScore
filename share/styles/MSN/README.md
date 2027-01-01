# Modified Stave Notation (MSN)

MSN style files created with help from the Royal National Institute of Blind People (RNIB).

They are based on the published guidelines for large print and MSN:

- RNIB: [Modified Stave Notation](https://www.rnib.org.uk/living-with-sight-loss/education-and-learning/music-education/modified-stave-notation/)
- UK Association for Accessible Formats (UKAAF), available from [ukaaf.org](https://www.ukaaf.org/service/music/):
  - B016: Modified Stave Notation: How to meet individual needs for large print music (2019)
  - MS03: Minimum standards: Clear and large print
  - G003: Creating clear print and large print documents (version 4, 2024)

The guidelines ask for clear sans serif text of at least 16 points without italics,
and thicker lines, but give no exact values for the notation. MSN is tailored to
each reader, so the styles are a starting point. Reviews and suggestions from
people who read or prepare MSN are welcome.

## Rules for MSN styles

The following rules are useful for any group of related styles, in particular these MSN styles:

1.  XML tags **must** be specified in the order that MuseScore Studio writes them when saving a
    style. Each tag must appear zero or one times per file. No duplicate tags are allowed.

2.  All files in the group **must** contain the same tags. If a tag appears in one file then it
    must appear in all files. Values within tags do not have to be the be the same in each file.

3.  Values that belong to the style **must** be listed in [`deviations.json`] with a reason. All
    others are set to MuseScore Studio's defaults, except the page setup, which is left out.

These rules enable MSN styles to benefit from future improvements to MuseScore Studio's default
style values, while also ensuring that users can quickly switch between different styles without
leaving any values in place from the previous style.

Run [`update_templates.py`] after changing a style. It writes the files in this form and updates
the defaults. See the [templates README].

[`deviations.json`]: /share/templates/deviations.json
[`update_templates.py`]: /share/templates/update_templates.py
[templates README]: /share/templates/README.md

## Creating or modifying styles

See [Wiki: Working with style files](https://github.com/musescore/MuseScore/wiki/Working-with-style-files).
