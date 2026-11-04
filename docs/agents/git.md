# Interacting with git

Git hooks for this repository, if made available, are at `.git/hooks`.

## Creating commits

When creating commits in this repository, use conventional commits. The `prepare-commit-msg` hook will ensure your commit message is well-formed: pay careful attention to any error messages produced by that hook and follow its instructions carefully.

Each commit must start with a subject line in the format "<type>[(scope)][!]: <short, imperative description of WHAT was done, max 50 chars>", then a newline, followed by a body which explains WHY this work was done. If the change breaks existing behaviour, include a footer beginning `BREAKING CHANGE:` which explains what behaviour is broken by this change. If a change resolves an issue, include a footer beginning `FIXES:` which indicates the resolved issue(s) either by issue number (e.g. #123) or as a relative path to the corresponding local issue markdown file.

The conventional commit types which may be used are: build, ci, chore, docs, feat, fix, perf, refactor, revert, style, and test.
