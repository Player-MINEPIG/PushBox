# Six Faces

[简体中文](README.md)

Six Faces is a sci-fi Sokoban-inspired puzzle game. Fit different modules to the six faces of a cube and use the properties of each tile to get past obstacles and reach the exit.

[Watch the bilingual trailer](Art/Trailer/SixFaces.mp4) · 33 seconds

## Documentation

| Topic | Document |
| --- | --- |
| Objectives, core loop, player experience, modules, and tiles | [Game Design Document](Docs/GDD.en.md) |
| Create levels, edit the campaign, verify solutions, edit guides, and work with JSON | [Level Authoring and Extension](Docs/LevelAuthoring.en.md) |
| Design and playtest Hard levels | [Hard Level Design and Playtesting](Docs/HardLevelDesign.en.md) |
| Level-by-level design checks and sample solutions (spoilers) | [Paired Campaign Review](Docs/PairedCampaignReview.en.md) |
| Edit the title screen, buttons, maps, and guides | [Editing the UI in UMG](Docs/UMGEditing.en.md) |
| Set up the project, build, test, and contribute | [Repository Guidelines](AGENTS.en.md) |
| Find trailer source material, render it, and check the output | [Development Trailer](Art/Trailer/README.en.md) |

## Windows Demo

Download the Windows ZIP from [GitHub Releases](https://github.com/Player-MINEPIG/PushBox/releases/latest), fully extract it, and run `PushBox.exe`.

Before a release, set a new three-part **Project Version** in UE under **Project Settings → Description** (for example, `0.1.0`) and commit it to `dev` with the code. After the project lead merges the pull request into `main`, Actions packages the Win64 Shipping build on the self-hosted Windows runner. GitHub CLI creates the matching tag (for example, `v0.1.0`) and release at the merge commit. A direct push, a tag, or closing a PR without merging does not trigger a release. Each version can be published once.

The workflow uses the [bilingual download instructions](Docs/ReleaseNotes.md). The release owner can add version-specific changes in both languages on GitHub.

To verify a release, check that its tag points to the merge commit. Download and extract the ZIP, open the title screen, enter the campaign, and check that progress survives a restart. If publishing fails, inspect the Actions logs and release drafts. Check for an existing version before retrying.

## Project Layout

Open [PushBox.uproject](Demo/PushBox/PushBox.uproject) in UE 5.5.4 and press Play in the [Title map](Demo/PushBox/Content/PushBox/Maps/Title.umap) to open the game or level editor. The UE project is named `PushBox`.

| Content | Location |
| --- | --- |
| Official level order, Normal and Hard layouts, and authoring tools | [Design](Demo/PushBox/Design/) · [Campaign manifest](Demo/PushBox/Design/OfficialCampaign.json) · [Original layouts](Demo/PushBox/Design/Boards/) |
| Maps, tiles, modules, and widget blueprints | [Content/PushBox](Demo/PushBox/Content/PushBox/) |
| Player controls, module behavior, and tile rules | [Player](Demo/PushBox/Source/PushBox/Player/) · [Equipment](Demo/PushBox/Source/PushBox/Equipment/) · [World](Demo/PushBox/Source/PushBox/World/) |
| Level loading and saving, campaign progress, and module inventory | [Boards](Demo/PushBox/Source/PushBox/Boards/) · [Campaign](Demo/PushBox/Source/PushBox/Campaign/) |
| UI and level editor | [UI](Demo/PushBox/Source/PushBox/UI/) |
| Automated tests | [Tests](Demo/PushBox/Source/PushBox/Tests/) |
| Engine and packaging configuration | [Config](Demo/PushBox/Config/) |
| Art and audio source files | [Art](Art/PushBox/) |

## Copyright and License

Copyright © 2026 Zhu Bohan. All Rights Reserved.

Personal study, research, and local modifications are welcome, as are gameplay videos, guides, and reviews that earn platform revenue. Redistribution, listing on any platform, and commercial use of the project or modified versions require the author's permission. See the [license terms](LICENSE) and the [English translation](LICENSE.en.md).
