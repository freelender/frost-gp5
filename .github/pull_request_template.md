## What and why

<!-- One or two sentences. Link the issue: Fixes #123 -->

## Checks

- [ ] `python -m unittest discover -s tests`
- [ ] `python tools/check_repository.py --require-empty-build`
- [ ] `python tools/check_format.py` and the C style rules in AGENTS.md
- [ ] Browser tests (`node tests/js/...`) for web changes; `VERSION` in `web/app.js` bumped everywhere
- [ ] New or changed effect: the AGENTS.md checklist, `tools/export_effects.py`, Effects list guide

## DSP and pedal

<!-- Cycle cost change and how it was taken: pedal-measured, or ARM bench estimate (NOT pedal-measured).
     What still needs a check on a pedal. Storage or preset compatibility notes. -->
