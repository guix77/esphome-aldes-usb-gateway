# v0.1.0 release checks

- Run the native, schema, package and four reference compilation checks on the final checkout.
- Publish the reviewed sources only after the maintainer's release decision.
- After the tag exists, run `tests/check_remote_packages.py` from a clean configuration directory and confirm the tag-validation workflow succeeds.
- Require successful GitHub CI checks before merging; enable Discussions and disable Wiki in repository settings if available.
- Publish release notes from CHANGELOG.md with the reference ESPHome version and the compatibility limits.

The preparation work does not itself publish a tag or firmware. The detailed
[release checks](docs/development.md#release-checks) define the technical gate.
