# Agent guidelines

## Scope and implementation

- Keep changes focused on the requested objective. Avoid unrelated refactoring, unnecessary complexity and speculative features.
- Keep investigations, tests and firmware builds proportionate to the change. Reuse existing evidence and avoid repeating checks without a reason. Follow the relevant safety invariants and validation requirements documented in the project.
- Distinguish observed facts, community reports, hypotheses, automated test results and hardware validation. A successful build or automated test does not establish hardware compatibility.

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
