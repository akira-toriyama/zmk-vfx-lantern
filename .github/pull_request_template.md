## Summary

<!-- What and why. -->

## Checklist

<!--
Delete the items the change does not touch. Only the maintainer can do the item marked
(maintainer); a pull request from anyone else needs the other items alone.
-->

- [ ] Commit subjects and the PR title follow glyph (`<:code:>[(scope)]<sigil> <subject>`; `glyph lint --range origin/main..HEAD`)
- [ ] `./scripts/build.sh` builds every target in build.yaml
- [ ] A change under `src/`: `./scripts/harness/run.sh` ends in `every program passed` (macOS or Linux, with clang; CI runs it too)
- [ ] A change under `tools/` or to `src/port.c`: `python3 -m unittest discover tools` passes
- [ ] (maintainer) A change to the rail, the USB rule or Kconfig was built into canon's halves (canon `./scripts/build-zmk.sh imprint --module <this checkout>`) before merging
- [ ] Hardware claims here carry a date (a check is repeated only when its first result failed or was ambiguous)
- [ ] README / CLAUDE.md updated where the change touches them

<!--
Maintainer only. The task footer is the last line of this text: the directive SetLane-task:, then
the task's body URL https://github.com/akira-toriyama/projects/blob/main/.furrow/bodies/<id>.md
and a <lane>. furrow reads this comment too, so no line in it starts with the directive.
-->
