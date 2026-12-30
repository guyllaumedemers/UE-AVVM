# UE-AVVM Framework (Actor-View-ViewModel)

[![Unreal Engine](https://img.shields.io/badge/Unreal%20Engine-5.8.4%20%2B-blue?logo=unrealengine&logoColor=white)](https://www.unrealengine.com/)
[![License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-PC%20%20%7C%20Console-lightgrey.svg)]()
[![GitHub issues](https://img.shields.io/github/issues/guyllaumedemers/UE-AVVM?style=flat-square)](https://github.com/guyllaumedemers/UE-AVVM/issues)
[![GitHub stars](https://img.shields.io/github/stars/guyllaumedemers/UE-AVVM?style=flat-square)](https://github.com/guyllaumedemers/UE-AVVM/stargazers)

**UE-AVVM** is a modular, decoupled Unreal Engine core framework built on top of the AVVM plugin. It serves as the foundation for a suite of Game Feature Plugins (GFPs) by providing core runtime systems, derived `GameFramework` actor base classes, and Lyra-inspired modularity without monolithic sample overhead.

## Table of Contents

- [Why UE-AVVM Framework?](#-why-ue-avvm-framework)
- [Core Modules & Features](#-core-modules--features)
  - [Core Modules](#core-modules)
  - [Included Game Feature Plugins (GFPs)](#included-game-feature-plugins-gfps)
- [Requirements & Dependencies](#-requirements--dependencies)
- [Installation](#-installation)
- [Quick Start & Integration](#-quick-start--integration)
- [Architecture Overview](#-architecture-overview)
  - [Architectural Layers](#architectural-layers)
  - [Runtime Data & Lifecycle Flow](#runtime-data--lifecycle-flow)
  - [Plugin Module Structure & Build Stripping](#plugin-module-structure--build-stripping)
- [Key Features](#-key-features)
  - [1. `AVVMOnline` & Deduplicated Storage (`FAVVMPlayerProfile`)](#1-avvmonline--deduplicated-storage-favvmplayerprofile)
  - [2. Bitmask Encoding — Inventory & Skills](#2-bitmask-encoding--inventory--skills)
  - [3. `AVVMDataTableEditor` — Slate Authoring & GFP Builders](#3-avvmdatatableeditor--slate-authoring--gfp-builders)
- [Automation Testing (Functional Test / Gauntlet)](#-automation-testing-functional-test--gauntlet)
- [Documentation](#-documentation)
- [Roadmap](#-roadmap)
- [Contributing](#-contributing)
- [License](#-license)

## 🎯 Why UE-AVVM Framework?

Vanilla Unreal Engine gives you strong building blocks, but scaling across a multi-feature project often causes tightly coupled `GameMode` classes, bloated worlds running unused subsystems, boilerplate glue code, and painful refactors. **UE-AVVM** extends core `GameFramework` actors with standardized hooks for modular gameplay, UI/ViewModels, and GFPs so you can inherit a clean baseline with minimal coupling.

## ✨ Core Modules & Features

Structured around an RAII-driven Actor-View-ViewModel architecture, **UE-AVVM** groups its runtime foundation into four core modules plus standalone Game Feature Plugins.

### Core Modules

| Module | Description | Key Capabilities |
| --- | --- | --- |
| **`AVVM`** | Core UI & Presentation Architecture | `AVVMComponent`, reference-counted `AVVMPresenter` UObjects, manual ViewModels, and tag-based `AVVMNotificationSubsystem` (`FInstancedStruct` type erasure). |
| **`AVVMGameplay`** | Gameplay Foundation | Derived `GameFramework` classes (`AVVMGameMode`, `AVVMGameState`, `AVVMPlayerState`, `AVVMCharacter`), async `FDataRegistryId` loading, and tag-based activation. |
| **`AVVMOnline`** | Backend & Online Services | REST/JSON request wrappers, notification payloads, and contracts (`AVVMOnlinePlayer`, `AVVMOnlineInventory`, `FAVVMPlayerProfile`). |
| **`AVVMDebugger`** | Developer & Diagnostic Tooling | Descriptor registration (e.g., cheat extensions) and ImGui immediate-mode debug drawing. |

### Included Game Feature Plugins (GFPs)

Each gameplay system is packaged as a standalone GFP across four pillars:

#### ⚔️ Core Gameplay & Interactions
- **World Interaction System:** Server-authoritative handshake ownership bridging into GAS via `EffectCauser` GameplayEffects (`UActorInteractionComponent`, `FInteractionExecutionRequirements`, `FInteractionExecutionContext`).
- **Weapon & Equippable Item Framework:** Data-oriented spawning, socketing, and triggering that dynamically registers `AttributeSets` and grants abilities without base-class bloat.

#### 📦 Economy & Progression Systems
- **Inventory & Content Gathering System:** Bit-encoded integer item schema (`FAVVMPlayerProfile::InventoryIds`) with `UItemObject`, `IInventoryProvider`, async loading, and automated equipment socketing.
- **Skill & Talent Progression System:** Mirrors the inventory bitfield layout to compress talent trees, tiers, and unlock states into minimal replication payloads that grant abilities via `AVVMAbilitySystemComponent`.

#### ⏱️ Flow & System Synchronization
- **Fencing & Deferred Event System:** Replicated Gameplay Tag gating (`UAVVMReplicatedTagComponent`) to synchronize loading screens, streaming, and backend auth across clients.
- **Batch Action & Content Processing System:** Pools registered objects and aggregates recurring logic into throttled, conditional execution windows to prevent frame-rate spikes.

#### 📊 Analytics & Session Management
- **Transaction History & Analytics:** Logs schema-agnostic Unreal JSON payloads with client replication for telemetry, recaps, and external analytics pipelines, or uses a lightweight tag-to-integer (`FGameplayTag` → `Int32`) mapping for low-bandwidth runtime replication during gameplay.
- **Team & Matchmaking Separation System:** Backend-agnostic abstraction mapping external player profiles into server-authoritative teams for AI threat evaluation, friendly-fire checks, and scoreboard ViewModels.

## 🛠️ Requirements & Dependencies

| Requirement | Version / Specification |
| --- | --- |
| **Unreal Engine** | **UE 5.7+** *(Badge targets 5.8.4+; compatible with 5.x with minor adjustments)* |
| **Language** | C++17 / C++20 & Blueprints |
| **Build Tool / IDE** | UnrealBuildTool (UBT) — Visual Studio 2022 or JetBrains Rider |
| **Target Platforms** | Windows *(PC / Console supported)* |

- **Required Built-in Plugins:** `GameFeatures` & `ModularGameplay` (dynamic `GFP_AddComponent` injection), `EnhancedInput` (input routing in `UAVVMAbilityInputComponent`), `GameplayAbilities` (GAS), `GameplayTags`, `DataRegistry` (`FDataRegistryId`), `StructUtils` (`FInstancedStruct`, core in UE 5.5+), `Json` & `JsonUtilities`. Recommended: `UMG` / `CommonUI` / `ModelViewViewModel`.
- **Internal & Third-Party Plugins:** `AVVM` (core dependency); `AVVMImGui` / `ImGui` *(optional, dev/editor only for `AVVMDebugger`)*.

---

## 🚀 Installation

### 1. Clone & Submodules

Install under `YourProject/Plugins/`. Only **UnrealImGui** is strictly required (for `AVVMImGui` / `AVVMDebugger`); other submodules are optional:

```bash
cd YourProject/Plugins
git clone [https://github.com/guyllaumedemers/UE-AVVM.git](https://github.com/guyllaumedemers/UE-AVVM.git)
cd UE-AVVM

# Required only if using AVVMImGui / AVVMDebugger
git submodule update --init --recursive Plugins/ImGui

# Optional: initialize all submodules at once
git submodule update --init --recursive

```

| Submodule | Path | Purpose | Required? |
| --- | --- | --- | --- |
| **UnrealImGui** | `Plugins/ImGui` | Immediate-mode debug UI backing `AVVMImGui` | **Yes** (for `AVVMImGui`) |
| **UEPlugins_DisableDefault** | `Plugins/UEPlugins_DisableDefault` | Optional plugin-disabling / startup-trimming utilities | Optional |
| **AsyncLoadingScreen** | `Plugins/AsyncLoadingScreen` | Optional loading-screen flow integration | Optional |

### 2. Project & Source Setup

1. Enable **AVVM**, target GFPs, and `AVVMImGui` (if used) in `.uproject` or **Edit > Plugins**.
2. Add framework modules (`AVVM`, `AVVMGameplay`, and optionally `AVVMOnline` or `AVVMDebugger`) to `Build.cs`.
3. Regenerate project files and compile with UBT (Visual Studio 2022 or JetBrains Rider).

## ⚙️ Quick Start & Integration

### 1. Demo Content

Open `Plugins/AVVM/Content/Levels/` in Unreal Editor to inspect the pre-wired demo map using `AVVMWorldSetting` and derived `GameFramework` classes (`AVVMGameMode`, `AVVMGameState`, `AVVMPlayerState`, `AVVMCharacter`).

### 2. Integrate into Your Own Project

1. **World Settings:** Set **World Settings Class** in **Project Settings > Engine > General Settings** to `AVVMWorldSetting` (or a subclass).
2. **Derived `GameFramework` Classes:** Inherit from or assign `AVVMGameMode` (supports `AVVMGameModeAdditive`), `AVVMGameState` (e.g., `UGameStateTransactionHistory`), `AVVMPlayerState`, and `AVVMCharacter`.
3. **Per-World Rules (Optional):** Attach `AVVMWorldRule` assets to toggle features or strip unused `UWorldSubsystem` instances per map (e.g., combat subsystems in lobbies).
4. **GFPs:** Enable target GFPs to inject components (`GFP_AddComponent`) onto `AVVM*` actors at runtime.
5. **CLI Override (Optional):** Pass `?GameModeOptions={AssetName}` (resolves `BP_{ProjectName}_{AssetName}`) to test additive match rules without changing map defaults.

## 🏗️ Architecture Overview

**UE-AVVM** separates core engine plumbing, presentation state, data boundaries, and gameplay features into loosely coupled layers composed per world and Actor via RAII-bound components, GFPs, and segmented `FDataRegistryId` handles.

### Architectural Layers

1. **World & Match Orchestration (`AVVMGameplay`):** `AVVMWorldSetting` & `AVVMWorldRule` strip unused `UWorldSubsystem` instances before allocation/ticking; `AVVMGameModeAdditive` decouples match rules (`ReadyToStartMatch` / `StartMatch` / `EndMatch`) with transient features, GFPs, components, and latent Blueprint events; derived actors expose server-authoritative init hooks.
2. **Actor-View-ViewModel Presentation (`AVVM`):** `AVVMComponent` binds `AVVMPresenter` and manual ViewModel lifetimes to the owning `Outer` Actor; `AVVMNotificationSubsystem` routes Gameplay Tag channels with `FInstancedStruct` payloads.
3. **Modular Feature Layer & DataRegistry Boundaries (GFPs):** Standalone GFPs inject components via `GFP_AddComponent`, exchange typed `FDataRegistryId` handles instead of hard `DataAsset` references.
4. **Cross-Cutting Services & Tooling:** `AVVMResourceManagerComponent` (async `DataRegistry` streaming per `Outer`), `AVVMAbilitySystemComponent` & `AVVMAbilityInputComponent` (async ability/attribute granting + tag/`InputId` routing), `AVVMTickScheduler` (MLFQ + Round Robin per-class tick aggregation), `AVVMOnline`, `AVVMDebugger`/`AVVMImGui`, and `AVVMDataTableEditor`.

### Runtime Data & Lifecycle Flow

```text
World Load
 └─► AVVMWorldSetting evaluates AVVMWorldRule assets
      └─► Strips unused UWorldSubsystems for the current map
           └─► AVVMGameMode activates AVVMGameModeAdditive extensions
                └─► Derived Actors initialize (GameState, PlayerState, Character)
                     └─► Game Feature Plugins inject components (GFP_AddComponent)
                          ├─► Exchange FDataRegistryId handles across plugin boundaries (no hard refs)
                          │    └─► AVVMResourceManagerComponent resolves domain-scoped data asynchronously
                          └─► AVVMComponent creates AVVMPresenter + Manual ViewModel
                               └─► Communicates via AVVMNotificationSubsystem (Gameplay Tags + FInstancedStruct)

```

### Plugin Module Structure & Build Stripping

To let UnrealBuildTool (UBT) cleanly strip cheats, debug overlays (such as ImGui), automated tests, and editor-only tooling from shipped builds—without `#ifdef` sprawl inside runtime gameplay files—structure each plugin or GFP with separate modules in `.uplugin` (modeled on `SkillSample`):

```text
{{PLUGIN_NAME}}/
├── Resources/
├── Source/
│   ├── {{PLUGIN_NAME}}/                  # Runtime gameplay module (shipped)
│   ├── {{PLUGIN_NAME}}AutomatedTest/     # Functional / Gauntlet / unit tests
│   ├── {{PLUGIN_NAME}}Debug/             # Cheats, ImGui views, diagnostic hooks
│   └── {{PLUGIN_NAME}}Editor/            # Slate tools, builders, validators
└── {{PLUGIN_NAME}}.uplugin

```

| Module Suffix | `Type` | `LoadingPhase` | Target / Build Configuration Notes |
| --- | --- | --- | --- |
| `{{PLUGIN_NAME}}` | `Runtime` | `Default` | Core gameplay logic; kept in shipping builds. |
| `{{PLUGIN_NAME}}AutomatedTest` | `DeveloperTool` / `UncookedOnly` | `Default` | Exclude from non-test/shipping targets and CI package profiles. |
| `{{PLUGIN_NAME}}Debug` | `DeveloperTool` / `ClientOnly` | `Default` | Gate on non-Shipping targets/rules so ImGui and cheat APIs stay out of release binaries. |
| `{{PLUGIN_NAME}}Editor` | `Editor` | `Default` | Never compiled into runtime, client, or server targets. |

* **Clean Shipping & Cert Stripping:** Cheats, debug drawers, and ImGui bindings stay isolated in `{{PLUGIN_NAME}}Debug`, reducing binary size, attack surface, and certification risk.
* **Faster Iteration & Smaller Recompiles:** Touching Slate panels (`Editor`) or test harnesses (`AutomatedTest`) does not invalidate runtime headers.
* **Acyclic Dependency Enforcement:** Runtime modules never `#include` `Editor`, `Debug`, or `AutomatedTest` headers; diagnostic and test modules depend *on* runtime.
* **Predictable Packaging & Gauntlet Runs:** `.uplugin` `Modules` entries make it explicit which binaries ship vs. run in automation.

## 🔑 Key Features

### 1. `AVVMOnline` & Deduplicated Storage (`FAVVMPlayerProfile`)

`AVVMOnline` bridges clients and REST APIs with Unreal JSON serialization and shared contracts (`AVVMOnlinePlayer`, `AVVMOnlineInventory`, `FAVVMPlayerProfile`) so standalone and online builds share one API. Packing per-player state into single bit-encoded integers inside `FAVVMPlayerProfile` keeps database records small, avoids duplicated metadata schemas, preserves a single source of truth across base-definition edits, and supports safe local edits before saving.

### 2. Bitmask Encoding — Inventory & Skills

Both systems pack instance-specific state into a single integer using their own dedicated bitmask schemas—`AVVMOnlineInventory` for inventory items and `AVVMOnlineSkill` for skills—and resolve it via a two-step pipeline: (1) map the extracted ID against the project global-ID DataTable within the corresponding schema's ranges, then (2) resolve FDataRegistryId, validate constraints, and async-load or grant via GAS.

* **Inventory (`InventoryIds`):** Packs item/attachment ID, container & grid position, stack count, and soulbound status; strips blacklisted items (e.g., in pre-game lobbies) before loading.
* **Skills & Talents:** Mirrors the layout with skill/node ID, tree column & row, rank/tier count, and unlock/mutation flag; validates allocations/tiers and directs `AVVMAbilitySystemComponent` to load and grant abilities/attributes.
* **Local Fallback & Stubbing:** Offline, prototype, or stubbed backend builds initialize from local `DataAsset`s using the same runtime API, with FTUE state serialized to disk and reloaded on subsequent launches.

### 3. `AVVMDataTableEditor` — Slate Authoring

A Slate editor utility for creating and editing inventory items, skills, and Actor-type FTUE Inventory Providers in place. It enforces schema-specific bitmask ranges (such as `AVVMOnlineInventory`, and `AVVMOnlineSkill`), dynamically provisions missing dependent assets on save, and stays extensible via decoupled GFP Builder Objects—registered and unregistered on lifecycle—to preserve acyclic dependency graphs.

## 🤖 Automation Testing (Functional Test / Gauntlet)

The matrix below tracks current Functional, Unit, and Gauntlet test coverage across core modules and GFPs:

| System / Module | Test Type | Coverage Status | Notes / Methodology |
| --- | --- | --- | --- |
| **AVVM Subsystem** | Functional | 🟢 **Passing** | Core lifecycle, initialization, and shutdown. |
| **AVVM Notification Subsystem** | Functional | 🟢 **Passing** | Payload routing and Presenter registration callbacks. |
| **AVVM Resource Manager Component** | Functional | 🟢 **Passing** | Latent commands validating async `DataRegistry` streaming. |
| **BatchSample** | Functional | 🟢 **Passing** | Conditional aggregation and bulk teardown (e.g., mass `AActor::Destroy`). |
| **TransactionSample** | Functional | 🟢 **Passing** | JSON parsing, serialization, and historical logging. |
| **InventorySample** | Unit / Functional | 🟢 **Passing** | Unit tests operational; **WIP** Gauntlet server-client handshake. |
| **SkillSample** | Unit / Functional | 🟢 **Passing** | Unit tests operational; **WIP** multi-client bitfield sync. |

## 📖 Documentation

* **Architecture & Core Concepts:** [AVVM Lifecycle & Design Principles](https://www.google.com/search?q=docs/architecture.md), [Messaging with `AVVMNotificationSubsystem`](https://www.google.com/search?q=docs/notifications.md), [World Configuration & Subsystem Stripping](https://www.google.com/search?q=docs/world-settings.md)
* **`AVVMOnline` & Data Strategy:** [Bitmask Encoding Specification](https://www.google.com/search?q=docs/bitmask-spec.md), [Global ID Mapping & `FDataRegistryId` Pipeline](https://www.google.com/search?q=docs/data-registry-pipeline.md), [Backend Stubbing & FTUE Disk Persistence](https://www.google.com/search?q=docs/backend-stubbing.md)
* **Gameplay Systems & GAS:** [Inventory](https://www.google.com/search?q=docs/inventory.md), [Skills](https://www.google.com/search?q=docs/skills.md), [World Interaction](https://www.google.com/search?q=docs/interaction.md), [GAS & Input Routing](https://www.google.com/search?q=docs/gas-setup.md)
* **Editor Tooling & Testing:** [CLI Testing with `AVVMGameModeAdditive`](https://www.google.com/search?q=docs/cli-testing.md), Slate Authoring & Validation (`AVVMDataTableEditor`)

## 🗺️ Roadmap

TBD!

## 🤝 Contributing

Contributions are welcome! Please read `CONTRIBUTING.md` before submitting a Pull Request. Fork, branch (`git checkout -b feature/AmazingFeature`), follow C++/Unreal standards, push, and open a PR.

## 📄 License

Distributed under the MIT License. See [LICENSE](https://www.google.com/search?q=LICENSE) for more information.