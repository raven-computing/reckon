#### Release notes:

* Computed result data will now be sorted by `scount` and library users can use the `RcnStatOptions.sortBy` option with a `RcnSortOption` value. `scount` enables sorting by a suitable metric by default and provides the `--sort` option to specifically control sorting. Use `--sort OFF` to disable this feature.
* `scount` now supports `--include-format` and `--exclude-format` options to filter by formats.
* Added CUDA and Protocol Buffer format support.
* We added precompiled *arm64* binaries for Linux and Windows.
* Fixed LOC totals display for files and formats that do not support logical-line counts.

See [Changelog](https://github.com/raven-computing/reckon/blob/v1.11.0/CHANGELOG.md).
