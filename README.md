# Codex Relay for Omarchy

![A sample book catalogue project with two of four tickets complete](preview.png)

Run a team of coding assistants from the Omarchy desktop. Pick a project folder, enter a goal and assign a provider, model and reasoning level to each role. The live board shows which ticket is active and when you need to step in.

**[Download the Linux x86-64 installer ZIP](https://github.com/pukekohetech/codex-relay/releases/latest/download/Codex-Relay-Omarchy.zip)** · [Setup and removal](distribution/README.md) · [Releases](https://github.com/pukekohetech/codex-relay/releases)

## Get started

The Marketplace widget launches the `codex-relay` executable on your PATH. The release ZIP includes both the desktop app and the widget.

If you installed the widget through the Marketplace, extract the ZIP and run `install -Dm755 app/codex-relay ~/.local/bin/codex-relay` from the extracted folder instead of running the full installer. See the [runtime dependencies](distribution/README.md#install). Remove the Marketplace widget with `omarchy plugin remove pukekohetech.relay`. This leaves the desktop application installed.

1. Install and sign in to a supported CLI. Codex is the default. Relay also has adapters for Antigravity, Claude Code, Grok and Pi. Provider support depends on the CLI version and your account.
2. Extract the release ZIP, open its folder in a terminal and inspect the installer. Run `bash install.sh` as your normal user. Use the release asset named **Codex-Relay-Omarchy.zip** for this step.
3. Click ⇄ on the bar or open Codex Relay from the app menu. Try a disposable project folder and set **Max agents** to 1 to inspect the plan before continuing.

## How it works

- **Ctrl+T** assigns the planner, researcher, builder, reviewer and verifier. Each ticket starts a new session. Agents take turns in a folder. Separate projects can run in separate windows.
- **Ctrl+P** opens permissions. Interactive review supports terminal approvals. Automatic handover closes a completed review session after a grace period and a check for running tools.
- **Ctrl+Enter** starts a run. Reuse the same folder and prompt to resume. The ticket count can grow as agents add follow-up work.

Agents can read and modify files and send context to their providers. Start with a backup and keep secrets out of the project. Review commands and provider costs. The project’s hidden `.codex-relay/` directory contains prompts, ticket history and agent reports. Exclude it from public commits unless you have reviewed its contents.

## Where to make changes

| Area | Starting point |
| --- | --- |
| Omarchy widget | [BarWidget.qml](BarWidget.qml) and [manifest.json](manifest.json) |
| Desktop interface | [src/Main.qml](src/Main.qml) |
| Application backend | [src/backend.cpp](src/backend.cpp) |
| Terminal handover | [src/handover.py](src/handover.py) and [handover tests](tests/test_handover.py) |
| Team instructions | [Relay instructions](src/relay/AGENTS.md) and [role descriptions](src/relay/roles) |

## Build and test

The build requires CMake 3.21 or newer. The desktop app uses C++17, Qt 6 Quick Controls and Python 3 on Linux. See the [dependency list](distribution/README.md). To build from a checkout and run the offscreen test suite:

```bash
bin/test
./build/codex-relay
```

To create a local installer ZIP after building, run `bash distribution/package.sh` with the zip utility installed. The archive is written to the parent of the checkout. The installer checks for an existing installation before copying files.

## Contributing

Issues and pull requests are welcome. Please include the Omarchy version, CLI name, steps to reproduce and a redacted error message. Never post account tokens, private prompts or full project logs.

Independent community project. See [LICENSE](LICENSE) for the MIT licence and template credits.
