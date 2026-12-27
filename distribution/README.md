# Codex Relay for Omarchy

![Example project with two completed tickets and two waiting](../preview.png)

Pick a project folder, describe the goal and assign a coding assistant to each role. Relay tracks the planner, researcher, builder, reviewer and verifier in a live ticket list. Agents take turns within a folder. New run opens a second window for a separate project.

## Install

This bundle targets x86-64 Omarchy Linux with the Omarchy 4 plugin system, Qt 6 Quick Controls, Python 3, GTK 4, PyGObject and Foot. The included app was built on Omarchy 4.0.0.alpha. It uses the Omarchy launcher and expects ~/.local/bin on your desktop PATH.

1. Extract the entire ZIP. Open a terminal inside the extracted Codex-Relay-Omarchy folder.
2. Inspect install.sh and run `bash install.sh` as your normal user. The installer checks file hashes, installs the app under ~/.local, copies the widget into the Omarchy plugin directory and adds it to the right of the bar. It leaves your keyboard shortcuts unchanged.
3. Open Codex Relay from the app menu or click ⇄ on the bar. If the bar has not refreshed, sign out and back in.

For a local build, install CMake, a C++17 compiler and the Qt 6 development packages, then run `bash install.sh --build` instead. On Arch the relevant packages include base-devel, cmake, qt6-base, qt6-declarative, qt6-svg, python, python-gobject, gtk4 and foot. Check for missing libraries if the bundled executable won't start. Avoid running downloads from unknown sources. Bundled hashes detect corruption, not publisher identity.

## First run

Install and sign in to at least one supported CLI under your own account. Relay defaults to Codex. It can also call Antigravity (agy), Claude Code, Grok and Pi. Each CLI needs its own working configuration. Availability, model IDs and reasoning levels vary. Leave the model blank to use the provider default.

Start with a disposable project folder and set Max agents to 1 for a planning pass. Try “Plan a small offline book catalogue with search and keyboard navigation.” Check the plan before using Go again with the same folder and prompt. Max agents limits ticket turns per run. Retries may make additional provider calls.

Agents can read and change files in the selected project and send context to the selected providers. Use a backup, exclude secrets and check usage charges. Relay keeps the prompt and tickets in .codex-relay inside that project. Keep that folder private when sharing projects.

- Ctrl+T opens the agent team. Ctrl+P opens permissions. Ctrl+Enter starts a run.
- Interactive review lets you inspect requests in a terminal. After a ticket reaches Done, automatic handover waits eight seconds and checks for child processes before ending the review session. Disable handover in Permissions to exit manually.
- In Trusted commands mode, Antigravity can open a fresh interactive attempt after an unattended denial. Check partial work before approving anything. Automatic Codex fallback is optional and shares the ticket with Codex.
- To resume, repeat the exact prompt in the same folder. For a blocked ticket, read the question, add your answer and move the ticket from board/blocked to board/ready before resuming.

## Optional desktop shortcut

If Super+Shift+R is free, add this line to ~/.config/hypr/bindings.lua on Omarchy 4.

```lua
o.bind("SUPER + SHIFT + R", "Codex Relay", "omarchy-launch-or-focus ^Codex.Relay.Team$ -- codex-relay")
```

## Remove

Close Relay and remove its widget from the bar in Omarchy settings. Remove the optional binding if added. Delete only these installed paths, using your XDG config directory if customised.

- ~/.config/omarchy/plugins/pukekohetech.relay
- ~/.local/bin/codex-relay
- ~/.local/share/applications/codex-relay.desktop
- ~/.local/share/icons/hicolor/scalable/apps/codex-relay.svg

Settings and project ticket folders remain. The source and test suite are in source/. The app includes Omarchy template code credited in LICENSE. Third-party agent clients and subscriptions are separate.
