Tables behind docs/INLINE_LIMIT.md. Not meant to be merged.

- hist64.tsv: calls and expansions in retail for each final cost
- residue64.tsv: the 117 sites that disagree with a limit of 64
- lost164.tsv: the matches main loses at 64, with the site, its cost and its frequency
- annotations.tsv: 345 workarounds and whether they are needed at 71 and at 64
- open64.tsv, leads64.tsv: open functions at both limits
- killset.tsv: for every callee, whether retail's callers show it to be inline or ordinary
- edits_at_64.diff: the 64 files edited at 64. Diagnostic: it forces 36 helpers inline
