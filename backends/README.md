# Backend implementations and research snapshots

| Directory | Role |
|---|---|
| [xinput/integration](xinput/integration/README.md) | Active integration baseline; shared headers for unified and tools |
| [xinput/stable](xinput/stable/README.md) | Exact master 1.5.0 reference |
| [xinput/dev-1.5.0](xinput/dev-1.5.0/README.md) | Exact dev-1.5.0 reference |
| [xinput/release-1.6.0](xinput/release-1.6.0/README.md) | Exact independent 1.6 candidate reference |
| [sdl3](sdl3/README.md) | Exact SDL3 POC, used in unified and independently built |
| [hid](hid/README.md) | Exact HID research reference |
| [steaminput](steaminput/README.md) | Exact SteamInput experiment |

All historical trees, including their original nested docs, tests and workflows, remain immutable. Nested workflows do not run as root workflows. Source branch/commit/tree pins are in [UPSTREAM_SOURCES.json](../UPSTREAM_SOURCES.json). Changes to specialized engines occur on their dedicated branches and are imported only via reviewed updates. This is not a merger of runtime implementations.

For players use the [current unified documentation](../docs/installer/README.md). Some imported backend guides are historical copies inherited from the standalone XInput project; they are not current instructions for SDL3, HID or Steam Input. The nested snapshots are intentionally unmodified.
