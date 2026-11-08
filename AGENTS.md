# AGENTS.md

Rules for AI agents working in this repository.

## Context

- Team project for the 2026 Epic AI MegaJam (November 12–15, 2026). Four people, remote, Windows.
- Unreal Engine 5.8. The project lives at the repository root.
- Some teammates are new to Unreal and Git.
- Reply to the user in Korean. Code, asset and folder names, commit messages, and all in-game text are in English.

## Working style

- Before multi-file or multi-step changes, state the plan and wait for explicit approval. An ambiguous reply is not approval.
- Ask when the user's intent is unclear. If you are blocked, stop and report instead of switching approaches.
- Verify engine and API behavior. Do not invent node, function, or menu names.
- Before creating a Blueprint or system, check for an existing one to extend. Build only what the current feature needs.
- Fix root causes. If you have to use a workaround, say so.
- Ask the user to test changes in PIE, and report the work as unverified until they confirm.
- When you finish, summarize the files you changed and what is left.

## Git

- Work on `main` by default. Create a short-lived branch only when the user asks for one, and merge and delete it soon after.
- To pull, confirm with the user that the Unreal Editor is closed, then run `git pull --rebase`. Pull before starting work.
- Each asset belongs to whoever created it. Before modifying an existing asset, ask the user to confirm its owner is not working on it.
- Before committing, show the file list and a one-line English commit message in imperative mood (for example, `Add jump to player character`), then wait for approval. Push right after the approved commit.
- Commit and push small changes often.
- If a push is rejected, pull as above and push again. If the pull reports conflicts, stop and list the conflicted files. Never resolve conflicts in binary files.
- Never commit `.env` files, keys, tokens, or packaged builds.

## Unreal

- Do not add C++ classes or modules without team agreement.
- Ask before deleting, moving, or renaming existing assets, and before changing project settings, plugins, `Config/*.ini`, or the `.uproject` file.
- When changing assets through MCP or scripts, change only the named targets. Never regenerate or overwrite existing assets in bulk.
- Before committing changes made through MCP, ask the user to save all in the editor.
- Team-made content goes under `Content/Game/`. Third-party assets stay in the folder they were imported into, outside `Content/Game/`, because that folder list becomes the third-party asset list at submission.
- Name assets with type prefixes (`L_`, `BP_`, `WBP_`, `ABP_`, `SM_`, `SK_`, `M_`, `MI_`, `T_`, `NS_`, `SFX_`, `BGM_`) and PascalCase, with no spaces or non-ASCII characters.

## Jam rules

- In-game text, audio, and the submission must be in English.
- Gameplay, levels, and art may only be created after the jam starts (November 12, 2026, 12:00 AM ET).
- No third-party trademarks or logos except the Unreal Engine logo. Content must suit ages 13 and up.
- A person submits the entry, never an agent.

## Never

- `git push --force`, `git reset --hard`, `git clean`, discarding all changes (`git checkout -- .`, `git restore .`), or rewriting pushed commits
