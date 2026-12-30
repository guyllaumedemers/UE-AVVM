# UE-AVVM Framework (Actor-View-ViewModel)

[![Unreal Engine](https://img.shields.io/badge/Unreal%20Engine-5.8.4%20%2B-blue?logo=unrealengine&logoColor=white)](https://www.unrealengine.com/)
[![License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-PC%20%20%7C%20Console-lightgrey.svg)]()
[![GitHub issues](https://img.shields.io/github/issues/guyllaumedemers/UE-AVVM?style=flat-square)](https://github.com/guyllaumedemers/UE-AVVM/issues)
[![GitHub stars](https://img.shields.io/github/stars/guyllaumedemers/UE-AVVM?style=flat-square)](https://github.com/guyllaumedemers/UE-AVVM/stargazers)

**UE-AVVM** is a modular, decoupled Unreal Engine core framework built on top of the AVVM plugin. It serves as the foundation for a suite of Game Feature Plugins by providing the core runtime systems and derived GameFramework actor base classes required to build scalable, maintainable gameplay architectures.

## Table of Contents

- [Why UE-AVVM Framework?](#-why-ue-avvm-framework)
    - [What problem does this solve?](#what-problem-does-this-solve)
    - [Why use this instead of vanilla UE5 GameFramework classes?](#why-use-this-instead-of-vanilla-ue5-gameframework-classes)
- [Core Modules & Features](#-core-modules--features)
    - [Core Modules](#core-modules)
    - [Gameplay & Ability Systems](#gameplay--ability-systems)
    - [Systems, Scheduling & Networking](#systems-scheduling--networking)
    - [Developer & Editor Tooling](#developer--editor-tooling)
    - [Included Game Feature Plugins (GFPs)](#included-game-feature-plugins-gfps)
        - [Core Gameplay & Interactions](#️-core-gameplay--interactions)
        - [Economy & Progression Systems](#-economy--progression-systems)
        - [Flow & System Synchronization](#️-flow--system-synchronization)
        - [Analytics & Session Management](#-analytics--session-management)
- [Requirements & Dependencies](#-requirements--dependencies)
    - [Required Unreal Engine Plugins](#required-unreal-engine-plugins)
    - [Internal & Third-Party Plugin Dependencies](#internal--third-party-plugin-dependencies)
- [Installation](#-installation)
    - [1. Clone the Repository (with Required Submodules)](#1-clone-the-repository-with-required-submodules)
    - [2. Submodule Reference](#2-submodule-reference)
    - [3. Project & Source Setup](#3-project--source-setup)
- [Quick Start & Integration](#-quick-start--integration)
    - [1. Explore the Included Demo Content](#1-explore-the-included-demo-content)
    - [2. Integrate into Your Own Project](#2-integrate-into-your-own-project)
- [Architecture Overview](#-architecture-overview)
    - [Architectural Layers](#architectural-layers)
    - [Runtime Data & Lifecycle Flow](#runtime-data--lifecycle-flow)
    - [Plugin Module Structure & Build Stripping](#plugin-module-structure--build-stripping)
- [Key Features](#-key-features)
    - [1. `AVVMOnline` & Standardized Backend Integration](#1-avvmonline--standardized-backend-integration)
    - [2. Deduplicated Backend Storage & ID Mapping (`FAVVMPlayerProfile`)](#2-deduplicated-backend-storage--id-mapping-favvmplayerprofile)
    - [3. `AVVMOnline` Bitmask Implementation — Inventory & Content Gathering System](#3-avvmonline-bitmask-implementation--inventory--content-gathering-system)
    - [4. `AVVMOnline` Bitmask Implementation — Skill & Talent Progression System](#4-avvmonline-bitmask-implementation--skill--talent-progression-system)
    - [5. Supporting Core Systems](#5-supporting-core-systems)
    - [6. `AVVMDataTableEditor` — Slate Authoring, Provisioning & GFP Extension Model](#6-avvmdatatableeditor--slate-authoring-provisioning--gfp-extension-model)
- [Automation Testing (Functional Test / Gauntlet)](#-automation-testing-functional-test--gauntlet)
- [Documentation](#-documentation)
- [Roadmap](#-roadmap)
- [Contributing](#-contributing)
- [License](#-license)

## 🎯 Why UE-AVVM Framework?

### What problem does this solve?

Vanilla Unreal Engine gives you great building blocks, but scaling them across a multi-feature project often leads to tightly coupled GameMode classes, bloated worlds running unnecessary subsystems, and painful refactors when features need to change or be removed. **UE-AVVM** bridges that gap by providing a lightweight, opinionated foundation built specifically for AVVM and Game Feature Plugins—giving you Lyra-inspired modularity without forcing you to adopt a massive, monolithic sample project.

### Why use this instead of vanilla UE5 GameFramework classes?

The framework extends core GameFramework actors with standardized hooks for modular gameplay and AVVM integration. Instead of rewriting boilerplate glue code in every project to connect Game Features, UI/ViewModels, and gameplay rules, you inherit from a clean, consistent baseline designed for zero-to-minimal coupling.

## ✨ Core Modules & Features

**UE-AVVM** is structured around a lightweight, RAII-driven Actor-View-ViewModel architecture and divided into four interconnected core modules alongside specialized runtime systems and developer tooling.

### Core Modules

| Module | Description | Key Capabilities |
| --- | --- | --- |
| **`AVVM`** | Core UI & Presentation Architecture | Implements the Actor-View-ViewModel pattern via `AVVMComponent`, reference-counted `AVVMPresenter` UObjects, manual ViewModels, and the tag-based `AVVMNotificationSubsystem` using `FInstancedStruct` type erasure. |
| **`AVVMGameplay`** | Gameplay Foundation | Provides derived `GameFramework` base classes supporting asynchronous resource loading via `FDataRegistryId` and an extensible, tag-based activation system for input and ability triggering. |
| **`AVVMOnline`** | Backend & Online Services | Exposes standardized backend request wrappers and notification payload structures with native Unreal JSON serialization/deserialization for seamless REST API integration. |
| **`AVVMDebugger`** | Developer & Diagnostic Tooling | Automatically registers descriptor contexts (e.g., cheat extensions) and leverages ImGui immediate mode for real-time in-game debug drawing. |

### Gameplay & Ability Systems

* **`AVVMAbilitySystemComponent`:** An extended `UAbilitySystemComponent` engineered for modern data workflows. Natively handles asynchronous loading, caching, and granting of Abilities and `AttributeSets` to prevent runtime frame hitches.
* **`AVVMAbilityInputComponent`:** A specialized input routing component that captures user input to trigger abilities registered via Gameplay Tags, with full native support for explicit `InputId` mapping.

### Systems, Scheduling & Networking

* **`AVVMResourceManagerComponent`:** A standalone asset management component that asynchronously loads data from `DataRegistry` and safely forwards resulting payloads to its owning `Outer`.
* **`AVVMTickScheduler`:** Aggregates Actor ticks on a per-class basis using a Multi-Level Feedback Queue (MLFQ) and Round Robin scheduling to distribute workloads evenly across frames.
* **`AVVMNetSynchronization`:** Monitors and registers individual feature states across the network, ensuring accurate visual synchronization of both local and simulated Actors on the client's UI.
* **`AVVMWorldSetting` & `AVVMWorldRule`:** Extends `AWorldSettings` for per-world modular configuration. Allows defining `AVVMWorldRule` assets to dynamically configure gameplay logic, toggle features, or conditionally strip `UWorldSubsystem` creation on a per-map basis.
* **`AVVMGameModeAdditive`:** A modular `UObject` extension for `AGameMode` (similar to Lyra's Experience system) that decouples match rules from the core game loop (`ReadyToStartMatch` / `StartMatch` / `EndMatch`). Supports injecting transient features, Game Feature Plugins, actor components, and latent Blueprint events—plus command-line testing via `GameModeOptions={AssetName}` (convention: `BP_{ProjectName}_{AssetName}`).

### Developer & Editor Tooling

* **`AVVMDataTableEditor`:** A Slate-based Unreal Editor authoring and validation utility for creating and editing DataTable entries across the inventory and skill systems—including item creation, skill definitions, and Inventory Provider (Actor-type FTUE) configurations. Enforces the AVVMOnlineInventory bitmask scheme, dynamically provisions missing dependent assets from the defined schema, and supports decoupled Builder Object registration by Game Feature Plugins (GFPs) without hard module dependencies.

### Included Game Feature Plugins (GFPs)

Each modular gameplay system is encapsulated as a standalone Game Feature Plugin, grouped into four pillars:

#### ⚔️ Core Gameplay & Interactions
  * **World Interaction System**: Server-authoritative handshake ownership protocol bridging into GAS via `EffectCauser` GameplayEffects (`UActorInteractionComponent`, `FInteractionExecutionRequirements`, `FInteractionExecutionContext`).
  * **Weapon & Equippable Item Framework:** Data-oriented spawning, socketing, and triggering for equippable items that dynamically register `AttributeSets` and grant abilities without base-class bloat.

#### 📦 Economy & Progression Systems
  * **Inventory & Content Gathering System**: Bit-encoded integer item schema (`FAVVMPlayerProfile::InventoryIds`) with `UItemObject`, `IInventoryProvider`, async loading, and automated equipment socketing.
  * **Skill & Talent Progression System**: Mirrors the inventory bitfield architecture to compress talent trees, tiers, and unlock states into minimal replication payloads that dynamically grant abilities via `AVVMAbilitySystemComponent`.

#### ⏱️ Flow & System Synchronization
  * **Fencing & Deferred Event System:** Server-authoritative event gating using replicated Gameplay Tags (`UAVVMReplicatedTagComponent`) to synchronize loading screens, streaming, and backend auth across clients.
  * **Batch Action & Content Processing System:** Pools registered objects and aggregates heavy, recurring logic into throttled, conditional execution windows to prevent frame-rate spikes.

#### 📊 Analytics & Session Management
  * **GameState Transaction History & Analytics:** Injects `UGameStateTransactionHistory` onto `AGameState` to log schema-agnostic Unreal JSON transaction payloads with client replication for leaderboards, recaps, and telemetry buffering.
  * **Team & Matchmaking Separation System:** Backend-agnostic abstraction mapping external player profiles into server-authoritative teams for AI threat evaluation, friendly-fire checks, and scoreboard ViewModels.

## 🛠️ Requirements & Dependencies

| Requirement | Version / Specification |
| --- | --- |
| **Unreal Engine** | **UE 5.7+** *(Badge targets 5.8.4+; compatible with 5.x with minor adjustments)* |
| **Language** | C++17 / C++20 & Blueprints |
| **Build Tool / IDE** | UnrealBuildTool (UBT) — Visual Studio 2022 or JetBrains Rider |
| **Target Platforms** | Windows *(PC / Console supported)* |

### Required Unreal Engine Plugins

Enable the following built-in plugins in your project's `.uproject` file before compiling **UE-AVVM**:

* **`GameFeatures`** & **`ModularGameplay`** — Required for dynamic component injection (`GFP_AddComponent`), Game Feature Plugin loading, and modular actor extension.
* **`GameplayAbilities`** *(GAS)* — Required by `AVVMAbilitySystemComponent`, `AVVMAbilityInputComponent`, World Interaction, Inventory, and Skill systems.
* **`GameplayTags`** — Used for tag-based notification channels (`AVVMNotificationSubsystem`), ability activation, and replicated fencing tags.
* **`DataRegistry`** — Required for asynchronous resource loading (`FDataRegistryId`) across `AVVMGameplay` and `AVVMResourceManagerComponent`.
* **`StructUtils`** — Provides `FInstancedStruct` for type-erased notification payloads *(built into core in UE 5.5+)*.
* **`Json`** & **`JsonUtilities`** — Required by `AVVMOnline` and `GameStateTransactionHistory` for JSON payload serialization.
* **`UMG` / `CommonUI` / `ModelViewViewModel`** — Recommended when binding `AVVMPresenter` manual ViewModels to UMG widgets.

### Internal & Third-Party Plugin Dependencies

* **`AVVM` (Core Plugin)** — Foundational dependency for all derived `GameFramework` classes, subsystems, and Game Feature Plugins.
* **`AVVMImGui` / `ImGui`** *(Optional — Dev/Editor only)* — Required by `AVVMDebugger` for immediate-mode in-game debug draw tools.

---

## 🚀 Installation

### 1. Clone the Repository (with Required Submodules)

**UE-AVVM** is intended to be installed as a project plugin under `Plugins/`. Only the **UnrealImGui** submodule is strictly required (specifically for `AVVMImGui` / debug tooling); the other submodules in the repository are optional integrations.

```bash
cd YourProject/Plugins
git clone https://github.com/guyllaumedemers/UE-AVVM.git
cd UE-AVVM

# Required only if using AVVMImGui / AVVMDebugger
git submodule update --init --recursive Plugins/ImGui

```

If you want to initialize all optional submodules at once:

```bash
git submodule update --init --recursive

```

### 2. Submodule Reference

| Submodule | Path | Purpose | Required? |
| --- | --- | --- | --- |
| **UnrealImGui** | `Plugins/ImGui` | Immediate-mode debug UI backing `AVVMImGui` | **Yes** (for `AVVMImGui`) |
| **UEPlugins_DisableDefault** | `Plugins/UEPlugins_DisableDefault` | Optional plugin-disabling / startup-trimming utilities | Optional |
| **AsyncLoadingScreen** | `Plugins/AsyncLoadingScreen` | Optional loading-screen flow integration | Optional |

### 3. Project & Source Setup

1. Enable **AVVM** (and any target Game Feature Plugins or `AVVMImGui` if using ImGui) in your `.uproject` or via **Edit > Plugins**.
2. Add the required framework modules to your target/game `Build.cs` (e.g., `AVVM`, `AVVMGameplay`, and optionally `AVVMOnline` or `AVVMDebugger`).
3. Regenerate project files and compile with UnrealBuildTool (Visual Studio 2022 or JetBrains Rider).

## ⚙️ Quick Start & Integration

### 1. Explore the Included Demo Content

Each Game Feature Plugin and the core **AVVM** plugin includes ready-to-run **DEMO content** so you can inspect and test the architecture immediately before building your own systems.

* **Demo Level Location:** `Plugins/AVVM/Content/Levels/` *(open the included DEMO level directly in the Unreal Editor)*.
* **What's Configured:** The demo map is pre-wired with the framework's complete multiplayer foundation:
* **Custom World Settings:** Uses `AVVMWorldSetting` to manage per-world configuration and conditional `UWorldSubsystem` stripping.
* **Derived `GameFramework` Classes:** Configured with `AVVMGameMode`, `AVVMGameState`, `AVVMPlayerState`, and `AVVMCharacter`—each containing custom initialization hooks designed for deterministic, server-authoritative multiplayer lifecycles.

### 2. Integrate into Your Own Project

Follow these steps to adopt **UE-AVVM** in a new or existing map:

1. **Set Your World Settings Class:** In **Project Settings > Engine > General Settings**, set **World Settings Class** to `AVVMWorldSetting` (or a derived subclass) so maps can consume `AVVMWorldRule` assets and strip unnecessary subsystems.
2. **Assign the Derived `GameFramework` Classes:** In your **GameMode** override (or World Settings), inherit from or assign:
* `AVVMGameMode` — Base game mode supporting modular `AVVMGameModeAdditive` extensions.
* `AVVMGameState` — Replicated match state with hooks for framework-wide systems (e.g., `UGameStateTransactionHistory`).
* `AVVMPlayerState` — Player-scoped state integrated with multiplayer initialization and AVVM lifecycles.
* `AVVMCharacter` — Base pawn/character wired for modular component injection and GAS/input hooks.

3. **Configure Per-World Rules (Optional):** Create an `AVVMWorldRule` asset and register it in your level's **World Settings** (`AVVMWorldSetting`) to toggle features or strip unused `UWorldSubsystem` instances for specific maps (e.g., stripping combat subsystems from UI-only or lobby levels).
4. **Inject Game Feature Plugins:** Enable your desired Game Feature Plugins (or custom GFPs built on AVVM) to dynamically inject components (`GFP_AddComponent`) onto your `AVVM*` actors at runtime.
5. **Test Additive Game Modes via CLI (Optional):** Override match rules without changing map defaults by passing the command-line argument:
```text
?GameModeOptions={AssetName}
```

*(Resolves assets following the naming convention `BP_{ProjectName}_{AssetName}` during server startup.)*

## 🏗️ Architecture Overview

**UE-AVVM** separates core engine plumbing, presentation state, data boundaries, and gameplay features into distinct, loosely coupled layers. Instead of accumulating logic inside a monolithic `GameMode`, persistent global ViewModels, or tightly coupled `DataAsset` references, runtime behavior is composed per world and per Actor using RAII-bound components, Game Feature Plugins, and segmented `FDataRegistryId` boundaries.

### Architectural Layers

1. **World & Match Orchestration (`AVVMGameplay`)**
* **`AVVMWorldSetting` & `AVVMWorldRule`:** Intercepts world initialization to apply per-map rules and conditionally strip unnecessary `UWorldSubsystem` instances before they allocate or tick.
* **`AVVMGameMode` & `AVVMGameModeAdditive`:** Replaces hardcoded match rules with modular `UObject` extensions that hook into `ReadyToStartMatch`, `StartMatch`, and `EndMatch`.
* **Derived `GameFramework` Actors:** `AVVMGameState`, `AVVMPlayerState`, and `AVVMCharacter` provide standardized, server-authoritative initialization hooks for multiplayer readiness and dynamic component injection.

2. **Actor-View-ViewModel Presentation (`AVVM`)**
* **`AVVMComponent` (RAII Lifecycle):** Lives on an owning Actor (`Outer`) and binds presentation lifetime directly to that Actor—eliminating stale caches and manual resets during seamless travel.
* **`AVVMPresenter` & Manual ViewModels:** Reference-counted `UObject` presenters own their manual ViewModel instances, keeping UI state localized to the Actor that drives it.
* **`AVVMNotificationSubsystem`:** Uses Gameplay Tag channels and `FInstancedStruct` type erasure so gameplay systems and UI layers communicate without hard type dependencies.

3. **Modular Feature Layer & DataRegistry Boundaries (GFPs)**
* Individual gameplay systems (World Interaction, Inventory, Skills, Fencing, Batch Processing, Team Management, Transaction History) live in standalone Game Feature Plugins injected onto `AVVM*` actors at runtime via `GFP_AddComponent`.
* **Segmented Data via `FDataRegistryId`:** Rather than hard-referencing concrete `DataAsset` pointers or headers across plugins, GFPs exchange typed `FDataRegistryId` handles across plugin and module boundaries. Each domain owns and validates its own DataRegistry sources independently, keeping dependency graphs acyclic and data cleanly segmented.
* **Network Synchronization:** Features stay synchronized across clients using `UAVVMReplicatedTagComponent` and `AVVMNetSynchronization`.

4. **Cross-Cutting Services & Tooling**
* **`AVVMResourceManagerComponent`:** Centralizes asynchronous resolution of `FDataRegistryId` handles across GFPs and `AVVMAbilitySystemComponent`, deferring asset loads until a feature is actually active to prevent frame hitches.
* **`AVVMOnline`:** Standardized backend wrappers with native Unreal JSON serialization for REST API integration.
* **`AVVMTickScheduler`:** Aggregates per-class Actor ticks through a Multi-Level Feedback Queue (MLFQ) and Round Robin scheduler.
* **`AVVMDebugger` / `AVVMImGui`:** Immediate-mode runtime debug tooling and descriptor registration, paired with **`AVVMDataTableEditor`**—a Slate-based authoring and validation suite supporting item creation, skill definitions, FTUE Inventory Provider setup, in-place row editing, dynamic missing-asset provisioning, AVVMOnlineInventory bitmask enforcement, and decoupled GFP Builder Object registration.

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

**UE-AVVM** pairs a lightweight, RAII-driven core architecture with modular Game Feature Plugins (GFPs) designed for seamless **backend integration**, **compact database storage**, and **deduplicated content mapping**.

### 1. `AVVMOnline` & Standardized Backend Integration

* **Role:** Bridges the game client, local runtime systems, and external web/REST APIs without leaking backend-specific types into gameplay or UI code.
* **Native JSON Serialization:** Exposes standardized backend request wrappers and predefined data structures extending the `AVVMNotificationSubsystem` payload hierarchy. All user-defined types natively support serialization and deserialization through Unreal JSON objects for effortless string conversion across external REST APIs.
* **Standardized Online Contracts:** Defines clear integration contracts (`AVVMOnlinePlayer`, `AVVMOnlineInventory`, and `FAVVMPlayerProfile`) so local standalone games and fully online titles share the exact same runtime API surface.

### 2. Deduplicated Backend Storage & ID Mapping (`FAVVMPlayerProfile`)

* **Core Design:** Rather than storing redundant, duplicated copies of item or skill definitions inside every player profile or account record in the backend database, **UE-AVVM** maps content elements to **unique IDs** and packs per-player state into **single bit-encoded integers** inside `FAVVMPlayerProfile`.

**Why It Matters:**
* **Smaller Backend Database Footprint:** Keeps per-player/per-account records minimal by referencing canonical definitions once instead of repeating full metadata schemas for every player.
* **No Duplicated Definitions:** Separates shared, authoritative content definitions (resolved locally or via `DataRegistry`) from individual player ownership and state, preventing the same content from being defined twice across profiles.
* **Single Source of Truth:** Updating an item or skill's base definition does not require migrating or rewriting historical player profile records in the database.
* **Safe Local Editing:** Runtime modifications (moving items, splitting stacks, allocating skill points) operate on a local copy and serialize cleanly back to the backend or disk on save.

### 3. `AVVMOnline` Bitmask Implementation — Inventory & Content Gathering System

* **Implementation Pattern:** Serves as the primary concrete implementation of the `AVVMOnline` bitmask scheme, storing every player item instance in `FAVVMPlayerProfile::InventoryIds` as a single bit-encoded integer that packs only instance-specific state:
  * Unique Item ID / Attachment ID *(mapped to the canonical definition)*
  * Target Storage Container & Grid Position
  * Stack Count
  * Character Soulbound Status

* **Runtime Bitmask Resolution Pipeline:** At runtime, the Inventory System unpacks and resolves each bitmask integer through a two-step lookup before loading any assets:
  1. **Parse & Map to Global ID DataTable:** Extracts the unique item/attachment ID from the bitmask and maps it against a project-defined DataTable of global IDs (which pairs item objects to unique IDs constrained within the ranges defined in `AVVMOnlineInventory`).
  2. **Retrieve `FDataRegistryId` & Async Load:** Uses the resolved mapping entry to retrieve the item's `FDataRegistryId` handle, evaluates it against the current component state (e.g., stripping blacklisted items in pre-game lobbies), and asynchronously loads the item definition at runtime.

* **Local DataAsset Fallback:** If inventory data is not provided by an external backend (such as in standalone, offline, or prototype builds), the system also supports defining and initializing items directly via local `DataAsset`s while keeping the same runtime API surface.
* **Backend Simulation & Stubbing:** Supports simulating a live backend by defining stub information locally—this is currently how backend behavior is tested and validated when instancing character inventory systems.

### 4. `AVVMOnline` Bitmask Implementation — Skill & Talent Progression System

* **Implementation Pattern:** Extends the exact same `AVVMOnline` bitmask scheme established by the Inventory system into character progression, storing every unlocked skill or talent node in `FAVVMPlayerProfile` as a single bit-encoded integer that packs only instance-specific state:
  * Unique Skill / Node ID *(mapped to the canonical skill definition)*
  * Tree Column & Row Position *(mirrors Container & Grid Position)*
  * Current Skill Rank / Tier Count *(mirrors Stack Count)*
  * Unlock / Mutation Status *(mirrors Soulbound / Custom Flag)*

* **Runtime Bitmask Resolution Pipeline:** At runtime, the Skill & Talent system unpacks and resolves each bitmask integer through a two-step lookup before granting any abilities:
  1. **Parse & Map to Global ID DataTable:** Extracts the unique skill/node ID from the bitmask and maps it against a project-defined DataTable of global IDs (pairing skill definitions to unique IDs so they are never duplicated across player accounts).
  2. **Retrieve `FDataRegistryId` & Async Load:** Uses the resolved mapping entry to retrieve the skill's `FDataRegistryId` handle, validates point allocations and max tier ranges against current component state, and directs `AVVMAbilitySystemComponent` to asynchronously load, cache, and grant the corresponding `GameplayAbility` or `AttributeSet` modifiers.

* **Local DataAsset Fallback:** If progression data is not provided by an external backend (such as in standalone, offline, or prototype builds), the system also supports defining and initializing skill trees directly via local `DataAsset`s while keeping the same runtime API surface.
* **Backend Simulation & Stubbing:** Supports simulating a live backend by defining stub information locally—allowing backend behavior and profile persistence to be tested and validated when instancing character skill systems.

### 5. Supporting Core Systems

* **`AVVMNotificationSubsystem`:** Tag-based messaging hub using `FInstancedStruct` type erasure to pass backend, inventory, skill, and UI payloads without hard type coupling.
* **`AVVMResourceManagerComponent`:** Asynchronous `FDataRegistryId` loader that keeps data segmented across plugin boundaries and prevents runtime frame hitches.
* **`AVVMWorldSetting` & `AVVMWorldRule`:** Custom `AWorldSettings` enabling per-map configuration and conditional `UWorldSubsystem` stripping.
* **`AVVMGameModeAdditive`:** Modular `UObject` match extensions (similar to Lyra's Experience system) with CLI testing support via `?GameModeOptions={AssetName}`.
* **`AVVMAbilitySystemComponent` & `AVVMAbilityInputComponent`:** Async ability/attribute granting paired with tag-based input routing and explicit `InputId` mapping.
* **`AVVMNetSynchronization` & `UAVVMReplicatedTagComponent`:** Replicated feature-state sync and server-authoritative tag fencing across clients.
* **`AVVMTickScheduler`:** Aggregates per-class Actor ticks via a Multi-Level Feedback Queue (MLFQ) and Round Robin scheduler.

### 6. `AVVMDataTableEditor` — Slate Authoring, Provisioning & GFP Extension Model

* **Purpose:** Provides a Slate-based authoring and editing workflow for DataTable entries so designers and engineers can create or modify inventory items, skill entries, and **Inventory Providers** (Actor-type First-Time User Experience / FTUE inventory definitions) without hand-editing raw rows.
* **Editing & Authoring Capabilities:**
  * Supports **item creation** and inventory schema entry authoring alongside skill system definitions.
  * Supports loading and **editing existing DataTable rows** in place while preserving schema constraints and references.
  * Defines **Inventory Providers** representing Actor-type FTUE inventory configurations (starter payloads, grant rules, and disk-serialized/stub-friendly setups for offline progression testing).

* **`AVVMOnlineInventory` Bitmask Enforcement:** Validates and visualizes bitmask layouts and ID ranges during authoring (for example, verifying an item's `ActorIdentifier` falls within the defined range for its `Category` type in `UInventorySample`), catching conflicting flags or invalid ranges before save.
* **Dynamic Asset & Dependency Creation:** Evaluates the defined data schema and dependency graph on author/save—dynamically generating missing dependent assets on demand so entries never ship with broken references.
* **Decoupled GFP Builder Object Registration:** Each major Game Feature Plugin (GFP) registers its own **Builder Object** into `AVVMDataTableEditor` (and unregisters on teardown) rather than introducing hard module dependencies into the core editor. This preserves acyclic dependency graphs, segmented data ownership with `FDataRegistryId`, and safe feature toggling.

> **Tip — Local `DataAsset` Fallback & Natural Progression Tracking:**
> When data is not provided by an external backend (such as in standalone, offline, or prototype builds), both the Inventory and Skill systems define and initialize content directly via local DataAssets while keeping the exact same runtime API surface. The framework actively serializes this FTUE (First-Time User Experience) representation to disk and automatically loads from it on subsequent launches—providing natural progression tracking out of the box without requiring a live backend.

## 🤖 Automation Testing (Functional Test / Gauntlet)

**Current Status Note:** Automated testing is actively under development across all core modules and GameFeature Plugins (GFPs) to ensure the API remains bulletproof against regression. The following matrix outlines the current validation coverage.

| System / Module | Test Type | Coverage Status | Notes / Methodology |
| --- | --- | --- | --- |
| **AVVM Subsystem** | Functional | 🟢 **Passing** | Validates core subsystem life-cycle, initialization, and shutdown sequences. |
| **AVVM Notification Subsystem** | Functional | 🟢 **Passing** | Tests payload routing reliability and Presenter registration callbacks. |
| **AVVM Resource Manager Component** | Functional | 🟢 **Passing** | Utilizes **Latent Commands** to thoroughly validate asynchronous asset streaming from the `DataRegistry`. |
| **BatchSample** | Functional | 🟢 **Passing** | Verifies conditional aggregation and bulk optimization paths (e.g., mass `AActor::Destroy`). |
| **TransactionSample** | Functional | 🟢 **Passing** | Validates JSON parsing stability, string serialization, and historical data logging. |
| **InventorySample** | Unit / Functional | 🟢 **Passing** | Unit Tests are fully operational. **WIP:** Server-client networking and multiplayer handshake testing under Gauntlet are currently being implemented. |
| **SkillSample** | Unit / Functional | 🟢 **Passing** | Unit Tests are fully operational. **WIP:** Multi-client synchronization tests for bit-encoded node unlocks are currently being implemented. |

## 📖 Documentation

Detailed guides, architectural breakdowns, and API references are organized by layer inside the `docs/` directory:

* **Architecture & Core Concepts**
  * [AVVM Lifecycle & Design Principles](https://www.google.com/search?q=docs/architecture.md) — RAII-bound Actor–View–ViewModel orchestration, GFP boundaries, and why the framework avoids singletons and tick-polling.
  * [Messaging with `AVVMNotificationSubsystem`](https://www.google.com/search?q=docs/notifications.md) — Registering Gameplay Tag channels and passing type-erased `FInstancedStruct` payloads.
  * [World Configuration & Subsystem Stripping](https://www.google.com/search?q=docs/world-settings.md) — Setting up `AVVMWorldSetting` and `AVVMWorldRule` assets to keep maps lightweight.

* **`AVVMOnline` & Data Strategy**
  * [Bitmask Encoding Specification](https://www.google.com/search?q=docs/bitmask-spec.md) — Bit layouts for `FAVVMPlayerProfile::InventoryIds` and Skill Tree integers.
  * [Global ID Mapping & `FDataRegistryId` Pipeline](https://www.google.com/search?q=docs/data-registry-pipeline.md) — Configuring project DataTables within `AVVMOnlineInventory` ID ranges and async loading flow.
  * [Backend Stubbing & FTUE Disk Persistence](https://www.google.com/search?q=docs/backend-stubbing.md) — Testing with local stub payloads and using local `DataAsset` fallbacks for natural progression tracking.

* **Gameplay Systems & GAS**
  * [Inventory & Content Gathering](https://www.google.com/search?q=docs/inventory.md)
  * [Skill & Talent Progression](https://www.google.com/search?q=docs/skills.md)
  * [World Interaction System](https://www.google.com/search?q=docs/interaction.md)
  * [Async GAS & Input Routing](https://www.google.com/search?q=docs/gas-setup.md) — `AVVMAbilitySystemComponent` and `AVVMAbilityInputComponent` setup.

* **Editor Tooling & Testing**
  * [CLI Testing with `AVVMGameModeAdditive`](https://www.google.com/search?q=docs/cli-testing.md) — Overriding match setups with `?GameModeOptions={AssetName}`.
  * Slate Authoring & Validation (`AVVMDataTableEditor`) — Creating/editing entries, FTUE Inventory Providers, dynamic asset creation, bitmask checks, and GFP Builder Objects.

## 🗺️ Roadmap

TBD!

## 🤝 Contributing

Contributions are welcome—see CONTRIBUTING.md. Fork, branch (git checkout -b feature/AmazingFeature), follow C++/Unreal standards, push, and open a PR.

## 📄 License

Distributed under the MIT License. See LICENSE for more information.