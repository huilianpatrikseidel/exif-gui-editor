# Changelog

All notable changes to **EXIF GUI Editor** will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [1.0.0] - 2026-12-14

### Added
- Non-destructive batch EXIF, IPTC, and XMP metadata editor for photos and videos powered by ExifTool.
- Gallery workspace with GPU-accelerated thumbnail grid, multi-selection, camera/GPS/type filters, sorting, and live preview of staged edits.
- Flexible Date & Time tools: relative offset adjustment, fixed calendar/time assignment, per-file timestamp parsing from filenames, sequential spacing, and optional filesystem modified/created date sync.
- Interactive OpenStreetMap workspace with unified filmstrip selection, manual GPS pin placement, GPX track matching, and linear GPS interpolation from neighbour files.
- Batch file renaming with customizable tokens and reusable user/workflow presets.
- Metadata privacy stripper and real-time text watermark preview & export.
- Multi-step Undo/Redo history with interactive history drawer for jumping across edits.
- Native GPU SDF interface powered by Gauderio UI Kit with Dark/Light/System themes, fractional UI scaling, and Portuguese/English localization.
- Built-in automatic update checker with SHA-256 verification and silent Windows installer handoff.
- Cross-platform packaging for Windows x64 (Inno Setup 7 with live GUIK shader), Linux Flatpak, and macOS Universal Bundle.

[Unreleased]: https://github.com/huilianpatrikseidel/exif-gui-editor/compare/v1.0.0...HEAD
[1.0.0]: https://github.com/huilianpatrikseidel/exif-gui-editor/releases/tag/v1.0.0
