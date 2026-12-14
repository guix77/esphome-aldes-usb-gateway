# Agent guidelines

## Scope and implementation

- Keep changes focused on the requested objective. Avoid unrelated refactoring, unnecessary complexity and speculative features.
- Keep investigations, tests and firmware builds proportionate to the change. Reuse existing evidence and avoid repeating checks without a reason. Follow the relevant safety invariants and validation requirements documented in the project.
- Prefer targeted local tests for the changed behavior and leave exhaustive checks to CI. Do not routinely repeat costly builds or validations already covered by CI, especially building all twelve Web firmware variants and validating their assembled artifacts. Run such checks locally only when a specific technical need justifies them, and explain that need before proceeding.
- Distinguish observed facts, community reports, hypotheses, automated test results and hardware validation. A successful build or automated test does not establish hardware compatibility.
- When a commit fixes a GitHub issue, include `Fixes #<number>` in that commit's message. For partial fixes, use `Refs #<number>` instead. A reference in the changelog or a later commit does not replace the reference in the corrective commit itself.

## Information ownership

Maintain a clear separation between the project's information sources:

- `TODO.md`: a concise, actionable list of remaining work. Link to relevant research or discussions rather than repeating their contents. Remove completed or obsolete tasks entirely; rewrite evolving or partially completed tasks to describe only what remains. Never retain implementation history or validation reports here.
- `docs/`: reference documentation for the current project, covering installation, usage, configuration, troubleshooting, architecture and development. Describe supported behavior and clearly state the limitations of experimental features.
- `research/`: protocol analyses, hypotheses, experiments, captures, evidence and validation records, including completed investigations and negative results. Keep evidence in one place and link to it from other documents when useful.
- `README*.md`: concise project introduction, compatibility, installation entry points and links to detailed documentation. Keep essential information aligned across languages.
- Web site: oriented toward everyday users and the Web installation workflow. Refer users to the documentation for advanced installation, configuration and development.
- `CHANGELOG.md`: history of changes between releases, not a task list or detailed research log.
- GitHub Discussions: community exchanges, protocol research, hardware feedback and validation. Issues: reproducible bugs and work accepted by the maintainer.

Keep information concise, avoid duplication across these locations, and update the relevant existing documentation when behavior or knowledge changes. Write shared technical documentation in English.

## Documentation changes

- Maintain a single authoritative location for each piece of information.
- Prefer updating existing documents. Create a new document only when it addresses a distinct subject that has no suitable existing location.
- Reference documentation describes current behavior and limitations, not the history of its implementation or validation.
- Keep bug investigations in their GitHub issues rather than creating parallel research documents.
- Do not persist routine test/build reports or session summaries in documentation.
- For protocol observations, retain the minimal excerpts needed for independent reproduction in `research/captures/`, with their provenance and any transformations explicitly recorded. Anonymize sensitive data when necessary, preserve relevant timing and byte-level evidence, avoid duplicate captures, and reference them from the relevant existing research documents. A summary or an external link alone is not sufficient; do not retain full logs when selected excerpts suffice.
- Do not turn untested ideas into detailed research documents. Record concise open questions until evidence is available.
- When updating documentation, consolidate or replace obsolete information instead of accumulating successive descriptions.

## External communication

- Never create, edit or post GitHub issues, comments, discussions or other community messages without explicit maintainer approval. Prepare drafts for review instead.
