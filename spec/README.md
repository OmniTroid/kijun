# The C++ standard (working draft)

The project tracks the C++ working draft from https://github.com/cplusplus/draft
(here at upstream commit `b43bf1d20967edad7773e2cb6b5f0a47a4624f09`, which includes the 2026-11 WG21 meeting motions,
heading toward C++29). The draft is not kept in this repository:

    spec/fetch-draft.sh

downloads its LaTeX source (`source/` and `tools/`) at that commit into `spec/draft/`
(ignored by git). A PDF can be built there with `latexmk -pdf std` in `spec/draft/source`.
The build and the tests do not need it; it is the reference for the rules.

To move to a newer draft, change `COMMIT` in `fetch-draft.sh` and run it again.

Note: the ratified ISO standard is a paid document. The working draft
matches it in substance and is what implementers normally use.

Spec examples (`\begin{codeblock}` in `draft/source/*.tex`, annotated with
`// error`, `// OK`, …) are meant to become conformance tests (not extracted yet).

Licence: the draft is ISO/IEC JTC1/SC22/WG21 material under its own terms and is
not covered by this repository's Apache-2.0 licence.
