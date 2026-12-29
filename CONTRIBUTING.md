# Contributing

Open draft feature PRs against dev. Promote dev to staging and staging to
master through reviewed pull requests. Wait for maintainer review before
queueing a merge. The queue runs the same required checks on the merge group.

Run CTest and the relevant browser or native checks described in README.md.
Keep runner-specific discovery in adapters and local execution behind explicit
confirmation. Avoid local paths, logs, generated binaries and live credentials.
Ship SDK changes against shared fixtures. Package and registry publication are
separate operations from source qualification.
