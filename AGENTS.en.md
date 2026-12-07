# Six Faces Repository Guidelines

[中文原文](AGENTS.md)

These guidelines apply throughout the repository. Check the current branch and working tree before starting. Report changes, verification results, and pending acceptance items in Chinese.

## Directory and Commit Scope

- `Docs/` holds design, authoring, and acceptance documents. Use the [GDD](Docs/GDD.en.md) for gameplay definitions and terminology. Update the relevant documents when settings or workflows change.
- `Demo/PushBox/PushBox.uproject` is the UE 5.5.4 project. Within it, `Source/` contains C++, `Content/` contains shared assets, `Config/` contains project configuration, and `Design/` contains level data and authoring tools.
- Keep temporary scripts, debug output, local tools, and machine-specific configuration in the ignored `.local/` folder at the repository root. Check the staging area before committing. Include only shared assets, documentation, source, and configuration required for builds. Exclude caches, build output, personal saves, credentials, and the local bridge plugin.

## Branches and Acceptance

1. The remote is [Player-MINEPIG/PushBox](https://github.com/Player-MINEPIG/PushBox). Branch from the latest `origin/dev` for new work. Check the task branch when resuming existing work. Preserve other uncommitted changes and use a separate worktree under `.local/` if needed.
2. Commit and push meaningful changes in logical groups. Open a PR against `dev` with the changes, verification steps, actual results, and limitations. Fix failing checks, merge into `dev` once they pass, and confirm the merge commit.
3. The project lead accepts the result and decides when to merge `dev` into `main`. Leave that release step to the lead unless explicitly instructed otherwise.

## Development with UEBox

Connect UEBox to the target project. On first setup, import the project and install the matching UnrealAgentLink version. Save editor changes before restarting. When multiple projects or worktrees are open, verify the full project path and engine version reported by the editor before editing assets.

Check the connection from the repository root in PowerShell. Use the local wrapper below or the installed `uebox` command in other environments.

```powershell
$project = (Resolve-Path 'Demo/PushBox/PushBox.uproject').Path
& '.\.local\uebox.cmd' doctor --project $project
& '.\.local\uebox.cmd' tools call ue_get_project_info --project $project
```

Specify the target project in subsequent editor calls too. Use the UE editor or its asset API to edit, save, and read back blueprints, levels, and data assets. After changing native parent classes or reflected fields, load the newly compiled types in the editor before saving dependent blueprints.

## Implementation and Verification

- **Support the standard UE pipeline.** Assets must open, edit, save, and play in the stock editor. Keep the bridge optional in the editor. Standard builds, packaging, and game runtime work independently of it.
- **Keep the project extensible.** Separate board rules, input, and presentation. Reuse existing rules and data formats when adding levels. When changing fields, account for loading and migrating old levels, saves, and automation tools.
- **Support designers and agents.** Expose commonly adjusted parameters in Details, Blueprints, data assets, or the existing editor. Give them clear names, defaults, and constraints. Use the same data and validation for hand edits and batch operations. Update the source of generated content and verify that regeneration preserves the changes.
- **Match verification to the change.** On gameplay branches, read [Hard Level Design and Playtesting](Docs/HardLevelDesign.en.md) and [Level Authoring and Extension](Docs/LevelAuthoring.en.md) before changing the campaign. Update the affected replays and playtest key decisions. For UI changes, see [Editing the UI in UMG](Docs/UMGEditing.en.md) and verify layout, interaction, and editability in UMG and at runtime. Run relevant `PushBox.Game` tests as needed. Tell designers where to edit and agents how to verify the result.
- **Verify compilation.** [GitHub Actions](.github/workflows/build.yml) builds `PushBoxEditor Win64 Development` in a separate directory. If a job queues, check whether the runner with the `ue-5.5.4` label is online. See Windows Build below for startup. Report compilation, automated tests, and hands-on playtesting separately.

## Windows Build

Install Unreal Engine 5.5.4, the Visual Studio 2022 C++ game development workload, and the Windows SDK. Point `UE_ROOT` to the engine installation. Run this command from the repository root in PowerShell.

```powershell
$project = (Resolve-Path 'Demo/PushBox/PushBox.uproject').Path
& "$env:UE_ROOT\Engine\Build\BatchFiles\Build.bat" PushBoxEditor Win64 Development "-Project=$project" -WaitMutex
```

GitHub Actions builds the same editor target on repository PRs targeting `dev` or `main` and on pushes to either branch. The runner requires the `ue-5.5.4` label and the `UE_ROOT` environment variable. Local runner files live in `.local/actions-runner/`. The runner accepts jobs while online. Maintainers review PRs from external forks before bringing trusted changes onto a repository branch for compilation.

The local runner builds as the current user. After a restart or sign-out, run `& '.\.local\actions-runner\run.cmd'` from the repository root to accept jobs again.
