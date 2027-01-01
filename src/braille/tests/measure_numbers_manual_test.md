# Measure numbers: keyboard and screen-reader acceptance

Use a build containing this change, NVDA and a Braille display. Automated
coverage is in `braille_tests`; these checks cover the real editor and device.

1. In Preferences, Braille, reach **Show measure numbers** with the keyboard.
   Confirm that NVDA announces a check box, its name and checked state. Toggle
   it with Space, including while the Braille panel is disabled. Restart the
   application and confirm that the setting persists.
2. Open a single-staff score. With numbers enabled, expect upper-cell digits
   with a number sign and one following blank. In a two-staff score, expect no
   number sign and blank padding below the number. Check alignment across 9/10
   and 99/100. An opening pickup numbered normally starts at 0; explicit
   numbering offsets remain intact.
3. Select a note, toggle the setting and return to the panel. The same musical
   item must remain selected. Confirm that neither the text refresh nor moving
   focus into the panel selects the first measure unexpectedly.
4. Route to the first and last cells of a number, especially cell zero. The
   corresponding measure must be selected without playback. Route to adjacent
   blank cells: they must not select a measure. Then route to notes and lyrics;
   their selection must still match the touched cells.
5. Test one through six bars and **According to the print system**, using both
   alignments. Bar-over-bar blocks each have one number. Section-by-section
   has a centered heading with a section number, lower-cell measure range and
   available print page/system reference. All measures of one staff precede
   those of the next staff. Music wraps without repeating the heading; wrapped
   music lines are indented two cells. One-bar display keeps its old format.
   Page Up and Page Down move between groups with stable section numbers;
   moving inside a group must not unnecessarily refresh the whole Braille text.
6. Check section numbering restarts, volta endings and multiple-measure rests.
   A rest's number routes to its first original measure. Test a group where
   the heading spans several fields, and a measure longer than 40 cells: no
   empty number-only line, missing music or repeated refresh is permitted.
   Route to the beginning and ending range numbers: they select the first and
   last represented original measures respectively. Section numbers, print
   references and the range separator must not select anything. Check that a
   rest spanning a fixed group boundary does not recur after Page Down.
7. Export BRF with numbers enabled and disabled. Check number signs, padding,
   continuation line numbers and the absence of marginal numbers when disabled.
   Section-by-section export follows the chosen alignment and exports the entire
   score in sections based on print systems, independently of the live bar count.
   Export the same score from page and continuous views: print references must
   agree and the original view/selection must remain intact. Repeat for a part
   with its own page-number offset. Disabling numbers hides entire section
   headings but retains the staff ordering. The lyrics table setting must not
   change musical number digits.
8. Confirm that arrow keys, Control+arrow keys, Tab, Escape and six-key input
   retain their previous behavior. The static help must not become a tab stop
   or be repeatedly announced when the check box changes.

Remaining manual risks: QML focus notifications and device-specific cursor
routing, especially at the start of a line, require real NVDA/display testing.
