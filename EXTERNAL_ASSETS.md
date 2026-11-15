# External Assets & Tools Record

> Official record for the 2026 Epic AI MegaJam submission ("Third-Party Assets" and "Tools Used").  
> Rule: Team-made content resides in `Content/Game/`. Third-party assets remain in their imported folders outside `Content/Game/`.

---

## 1. Third-Party Sound Effects (SFX)

### 1.1 Kenney Game Audio
- **Author**: Kenney ([kenney.nl](https://kenney.nl))
- **License**: [CC0 1.0 Universal (Public Domain Dedication)](https://creativecommons.org/publicdomain/zero/1.0/)
- **Import Location**: `Content/Game/Audio/`

| Doc Item | In-Game Role | Kenney Source Asset | Target Project Asset | Status |
| :--- | :--- | :--- | :--- | :--- |
| **10.1** | Footsteps - Stone Road | `footstep_concrete_000~003.ogg` | `SFX_Step_Stone_01~04` | Imported |
| **10.1** | Footsteps - Dirt & Grass | `footstep_grass_000~003.ogg` | `SFX_Step_Grass_01~04` | Imported |
| **10.1** | Footsteps - Snow | `footstep_snow_000~003.ogg` | `SFX_Step_Snow_01~04` | Imported |
| **10.1** | Footsteps - Wooden Deck | `footstep_wood_000~003.ogg` | `SFX_Step_Wood_01~04` | Imported |
| **10.1** | Interaction - Lift | `drop_001.wav` | `SFX_Action_Lift` | Imported |
| **10.1** | Interaction - Place | `drop_002.wav` | `SFX_Action_Place` | Imported |
| **10.1** | Door / Window / Barrel Open | `open_002.wav` | `SFX_Action_Open` | Imported |
| **10.1** | Door / Window / Barrel Close | `close_002.wav` | `SFX_Action_Close` | Imported |
| **10.1** | Hook / Latch Release | `metalLatch.ogg` | `SFX_Action_Unhook` | Imported |
| **10.1** | Fire - Ignite | `torch_light.ogg` | `SFX_Fire_Ignite` | Pending Freesound download |
| **10.1** | Fire - Extinguish | `whoosh_soft.ogg` | `SFX_Fire_Extinguish` | Pending Freesound download |
| **10.1** | Magic Sparkle (Story Alteration) | `magic_sparkle_01.ogg` | `SFX_Magic_Sparkle` | Pending Freesound download |
| **10.2** | Objective / Progress Updated | `confirmation_001.wav` | `SFX_Notify_Objective` | Imported |
| **10.2** | Tutorial / Instruction Popup | `pluck_001.wav` | `SFX_Notify_Popup` | Imported |
| **10.2** | Suspicion Rising Warning | `error_001.wav` | `SFX_Suspicion_Warn` | Imported |
| **10.2** | Suspicion Continuous Detection Loop | [692550 by iut_Paris8](https://freesound.org/people/iut_Paris8/sounds/692550/) (CC BY-NC 4.0, downmixed to Mono) | `SFX_Suspicion_Loop` | Source file prepared in `SourceData/Audio/ForImport/` |
| **10.2** | Suspicion Max (Wake-up Alert) | `error_008.wav` | `SFX_Suspicion_Bust` | Imported |
| **10.3** | UI Navigation / Hover | `rollover2.wav` | `SFX_UI_Hover` | Imported |
| **10.3** | UI Select / Confirm | `click_002.wav` | `SFX_UI_Select` | Imported |
| **10.3** | UI Cancel / Back | `back_001.wav` | `SFX_UI_Cancel` | Imported |
| **10.3** | Window Open (Dialogue & Pause) | `open_001.wav` | `SFX_UI_WindowToggle` | Imported |
| **10.3** | Window Close (Dialogue & Popup Dismiss) | `close_001.wav` | `SFX_UI_WindowClose` | Source file prepared in `SourceData/Audio/ForImport/` |
| **10.3** | Dialogue Typewriter Letter | `tick_002.wav` | `SFX_UI_DialogueTick` | Imported |
| **10.3** | Dialogue Next Sentence | `switch_001.wav` | `SFX_UI_DialogueNext` | Imported |
| **10.3** | Settings Volume Slider Adjust | `scroll_001.wav` | `SFX_UI_Slider` | Imported |

---

### 1.2 Freesound.org
- **Source**: [freesound.org](https://freesound.org)
- **License**: CC0 1.0 Universal (Public Domain)
- **Import Location**: `Content/Freesound/Audio/`

| Doc Item | In-Game Role | Search Keyword / Source Audio | Target Project Asset | Status |
| :--- | :--- | :--- | :--- | :--- |
| **10.4 (Sun)** | Pot Boiling Bubbles | `pot boiling water bubbles loop` | `SFX_Sun_PotBoil` | Ready for import |
| **10.4 (Sun)** | Dog Bark | `dog bark single cheerful` | `SFX_Sun_DogBark` | Ready for import |
| **10.4 (Sun)** | Bone Chew / Crunch | `bone chew crunch bite` | `SFX_Sun_BoneChew` | Ready for import |
| **10.4 (Sun)** | Hidden Child Leaving Barrel | `barrel pop rustle` | `SFX_Sun_BarrelPop` | Ready for import |
| **10.4 (Sun)** | Night Crickets Ambience (Loop) | `night crickets warm evening loop` | `SFX_Sun_AmbCrickets` | Ready for import |
| **10.4 (Snow)** | Snowball Rolling Sound (Loop) | `rolling snowball crunch loop` | `SFX_Snow_RollLoop` | Ready for import |
| **10.4 (Snow)** | Snowball Placed / Dropped (Thud) | `snow impact heavy soft thud` | `SFX_Snow_Thud` | Ready for import |
| **10.4 (Snow)** | Snow Pile Dissolve / Melt | `snow dissolve poof magic` | `SFX_Snow_MeltPoof` | Ready for import |
| **10.4 (Snow)** | Spring Birds Ambience (Loop) | `spring birds chirping peaceful loop` | `SFX_Snow_SpringBirds` | Ready for import |
| **10.4 (Wind)** | Gust Signal: Inhale | `wind whoosh inhale intake` | `SFX_Wind_GustInhale` | Ready for import |
| **10.4 (Wind)** | Gust Signal: Strong Gust | `heavy wind gust howling` | `SFX_Wind_GustBlow` | Ready for import |
| **10.4 (Wind)** | Gust Signal: Calming Down | `wind dying down exhale` | `SFX_Wind_GustCalm` | Ready for import |
| **10.4 (Wind)** | Ship Creak (Hanging Lamp) | `creak1.ogg` (Kenney) | `SFX_Wind_ShipCreak` | Imported |
| **10.4 (Wind)** | Thunder Clatter | `distant thunder roll` | `SFX_Wind_Thunder` | Ready for import |
| **10.4 (Wind)** | Bucket Pulley Collision | `bucket pulley metal clank` | `SFX_Wind_PulleyClank` | Ready for import |
| **10.4 (Wind)** | Sail Rope Strain / Reef | `rope strain pull sail` | `SFX_Wind_RopePull` | Ready for import |
| **10.4 (Wind)** | Water Leak / Slosh | `water leak splash trickling` | `SFX_Wind_WaterLeak` | Ready for import |
| **10.4 (Wind)** | Cork Rolling | `wood cylinder roll hollow` | `SFX_Wind_CorkRoll` | Ready for import |
| **10.4 (Wind)** | Cork Snug Fit / Plugged | `cork plug pop in tight` | `SFX_Wind_CorkPlug` | Ready for import |
| **10.4 (Wind)** | Bilge Water Hand Pump | `bilge water pump mechanical stroke` | `SFX_Wind_Pump` | Ready for import |
| **10.4 (Room)** | Book Page Turn | `bookFlip1.ogg` (Kenney) | `SFX_Room_PageTurn` | Imported |
| **10.4 (Room)** | Sand Trickle in Hourglass | `sand trickle hourglass` | `SFX_Room_SandTrickle` | Ready for import |
| **10.4 (Room)** | Hourglass Flipped (Thud) | `hourglass flip wood table thud` | `SFX_Room_HourglassFlip` | Ready for import |
| **10.4 (Room)** | New Year "Huh?" Voice | `question_001.wav` (Kenney) | `SFX_Room_NewYearHuh` | Imported |

---

## 2. Third-Party Animations

All clips below are retargeted onto the team's villager meshes (`SK_VillagerChild`, `SK_VillagerAdult`) or the baby god meshes (`SK_BabySnow`, `SK_BabySun`, `SK_BabyWind`) and stored under each source's folder, outside `Content/Game/`. Only the retargeted clips are in the project; the original source clips are not included.

The team added footstep notifies to Mixamo `Walking` (Child, Adult) and `Running` (Child) and to UAL1 `Sprint_Loop` (Child) and `Jog_Fwd_Loop` (Adult); the source motion is unchanged.

### 2.1 Children Animations (SoerGame)
- **Source**: Fab, paid ([listing](https://www.fab.com/listings/4719fa13-929e-46b0-8dc9-5e6407d53fcd))
- **License**: Fab Standard License
- **Import Location**: `Content/ChildrenAnimations/Retargeted/Child/`, `Content/ChildrenAnimations/Retargeted/BabySnow/`

| Source Clip | Retargeted To | In-Game Role |
| :--- | :--- | :--- |
| `AS_HideAndSeek` | Child | Hide-and-seek: hiding, getting up from the barrel |
| `AS_HideAndSeek2` | Child | Hide-and-seek: seeker looking around |
| `AS_CountsAndGoesToSeek` | Child | Counting with eyes covered |
| `AS_SmallChildRunning` | Child | Playing while exhausted (Sun) |
| `AS_Jumping` | Child | Cheering |
| `AS_Laughs2` | Child | Finding and pointing |
| `AS_DrawingOnAsphalt` | Child | Drawing on the ground |
| `AS_LittleGirl` | Child | Ending: standing and waiting |
| `AS_PlayingInSabdbox2` | Snow god (`SK_BabySnow`) | Snow god kneeling on its cloud in the Snow chapter sky (the 2.4–17.3 s part, looped) |

### 2.2 Pirate Animations (SoerGame)
- **Source**: Fab, paid ([listing](https://www.fab.com/listings/26f516a0-f151-44d2-9ebe-78d7121e55de))
- **License**: Fab Standard License
- **Import Location**: `Content/PirateAnimations/Retargeted/Adult/`

| Source Clip | Retargeted To | In-Game Role |
| :--- | :--- | :--- |
| `AS_CaptainOnBridge`, `AS_PipeSmoke` | Adult | Common idle |
| `AS_SteeringTheHelm`, `AS_SteeringTheHelm2`, `AS_HeavyTurn` | Adult | Father: steering the helm |
| `AS_RopePull2` | Adult | Sail hand: pulling the rope |
| `AS_DrunkPirateSitting` | Adult | Sun parents: dozing while seated |
| `AS_SpyglassDiscovery` | Adult | Pointing |
| `AS_ManOverboard` | Adult | Calling out / shouting |
| `AS_BarWipe` | Adult | Sun mother: cooking |
| `AS_HorizonLook` | Adult | Wind sailor: looking into the distance |
| `AS_DeckWash` | Adult | After the storm: washing the deck |
| `AS_PickUpBag`, `AS_BagCarry` | Adult | Carrying a sack |
| `AS_DiggingUpTreasure` | Adult | Snow village: shoveling snow |

### 2.3 Mixamo
- **Author**: Adobe ([mixamo.com](https://www.mixamo.com))
- **License**: [Mixamo Additional Terms](https://www.adobe.com/content/dam/cc/en/legal/servicetou/Mixamo-Addl-Terms-en_US-20210623.pdf) (effective June 23, 2021) and the [Adobe General Terms of Use](https://www.adobe.com/legal/terms.html)
  - Characters and animations may be used royalty-free in personal, commercial, and non-profit projects, including video games ([Mixamo FAQ](https://helpx.adobe.com/creative-cloud/faq/mixamo-faq.html))
  - No credit to Adobe or Mixamo is required ([Adobe Community Mixamo FAQ](https://community.adobe.com/questions-696/mixamo-faq-licensing-royalties-ownership-eula-and-tos-589400)); neither terms document asks for attribution
  - Raw character and animation files may not be distributed on their own; the project ships only clips retargeted onto its own meshes
  - Mixamo content may not be used to create, train, or improve machine learning or AI systems (Mixamo Additional Terms)
- **Import Location**: `Content/Mixamo/Retargeted/`

| Source Clip | Retargeted To | In-Game Role |
| :--- | :--- | :--- |
| Walking | Child, Adult | Common walk |
| Running | Child | Village kids run |
| Breathing Idle, Happy Idle | Child | Village kids idle variations |
| Looking Around | Child, Adult | Looking around |
| Surprised | Child | Surprised |
| Yawn | Child | Yawning / tired |
| Talking | Child, Adult | Talking gestures |
| Waving | Child | Waving |
| Standing Yell | Adult | Shouting |
| Flying | Sun god (`SK_BabySun`), Wind god (`SK_BabyWind`) | Baby gods idling in the sky; the forward travel is removed so the clip loops in place |

### 2.4 Universal Animation Library and Universal Animation Library 2 (Quaternius)
- **Author**: Quaternius ([UAL](https://quaternius.com/packs/universalanimationlibrary.html), [UAL2](https://quaternius.com/packs/universalanimationlibrary2.html))
- **License**: [CC0 1.0 Universal](https://creativecommons.org/publicdomain/zero/1.0/)
- **Import Location**: `Content/Quaternius/UAL1/Retargeted/`, `Content/Quaternius/UAL2/Retargeted/`

| Source Clip | Retargeted To | In-Game Role |
| :--- | :--- | :--- |
| UAL1 `Idle_Loop` | Child | Protagonist and kids idle |
| UAL1 `Sprint_Loop` | Child | Protagonist run |
| UAL1 `Jump_Start`, `Jump_Loop`, `Jump_Land` | Child | Protagonist jump |
| UAL1 `Push_Loop` | Child | Pushing the snowball |
| UAL1 `Jog_Fwd_Loop` | Adult | Adult run |
| UAL2 `Idle_FoldArms_Loop` | Adult | Sun parents: arms folded |

### 2.5 Free Interaction Animation (voxel vision)
- **Source**: Fab, free Personal tier ([listing](https://www.fab.com/listings/db51ee37-e209-4834-a7f5-7e71c14011ad))
- **License**: Fab Standard License
- **Import Location**: `Content/Free_Interaction_Animation/Retargeted/`

| Source Clip | Retargeted To | In-Game Role |
| :--- | :--- | :--- |
| `anim_OpenDoor_Push_R` | Child | Opening a door and going in |
| `anim_ReachLever`, `anim_PullLever`, `anim_IdleLever`, `anim_ExitLever` | Adult | Hold sailor: working the pump lever |

### 2.6 Free Sample Animation Set (VanillaLoop)
- **Source**: Fab, free ([listing](https://www.fab.com/listings/5b737d10-b4cd-4294-8f6b-757b9088039d))
- **License**: Fab Standard License
- **Import Location**: `Content/FreeSampleAnimationSet/Retargeted/`

| Source Clip | Retargeted To | In-Game Role |
| :--- | :--- | :--- |
| `A_Push_Heavy_01_Loop` | Child, Adult | Child: pushing the snowball (alternative). Adult: holding the hull leak with both hands |
| `A_Pull_Rope_2H_01_Loop` | Adult | Sail hand: pulling the rope (alternative) |

### 2.7 Ultimate Animated Animal Pack (Quaternius)
- **Author**: Quaternius ([Ultimate Animated Animal Pack](https://quaternius.com/packs/ultimateanimatedanimals.html))
- **License**: [CC0 1.0 Universal](https://creativecommons.org/publicdomain/zero/1.0/)
- **Downloaded From**: `ShibaInu.fbx` in the [poly.pizza copy](https://poly.pizza/m/y4wdQpg767) of the pack, listed there as Public Domain (CC0); the pack's own Google Drive download was over its quota
- **Import Location**: `Content/Quaternius/AnimalPack/ShibaInu/`

Unlike the clips above, this is a whole model imported as-is with its own skeleton, not retargeted: the Shiba Inu skeletal mesh, its materials, and its 12 clips. The FBX's duplicate `AnimalArmature|*` takes were left out.

| Source Clip | In-Game Role |
| :--- | :--- |
| `Idle`, `Idle_2`, `Idle_2_HeadLow`, `Walk`, `Gallop`, `Gallop_Jump`, `Jump_ToIdle`, `Eating`, `Attack`, `Death`, `Idle_HitReact_Left`, `Idle_HitReact_Right` | Intended for the Sun chapter dog |

---

## 3. AI-Generated Music (Suno)

- **Tool**: [Suno](https://suno.com), Pro plan, model v6
- **Generated**: 2026-11-15, downloaded as WAV; all tracks are instrumental, and the Remix, Cover and Extend features were not used
- **Prompts and settings**: `SourceData/Audio/BGM/BGM_prompts.md` (tab, styles, exclude styles and settings for each track)
- **Source Files**: `SourceData/Audio/BGM/` (unedited WAV files with the metadata Suno embedded)
- **Import Location**: `Content/Game/Audio/BGM/`

| Track | In-Game Role |
| :--- | :--- |
| `BGM_MainMenu` | Main menu |
| `BGM_BabyRoom` | Baby gods' room |
| `BGM_Epilogue` | Epilogue |
| `BGM_SunCalamity`, `BGM_SnowCalamity`, `BGM_WindCalamity` | Each chapter while its calamity lasts |
| `BGM_SunRecovery`, `BGM_SnowRecovery`, `BGM_WindRecovery` | Short track when each chapter's calamity is lifted |

---

## 4. AI-Generated Sound Effects

Custom game audio designed and synthesized via AI DSP (Digital Signal Processing) & procedural spectral audio algorithms:

| Target Asset | Role | Generation Method & Acoustic Profile | Status |
| :--- | :--- | :--- | :--- |
| `SFX_UI_SliderTick` | Volume Slider Step Adjust | 38ms marimba/wood micro-tick (580Hz fundamental + 1160Hz harmonic, steep exponential decay, anti-clipping) | Created & Imported |
| `SFX_UI_WindowCloseSoft` | Menu / Window Soft Close | 130ms gentle watercolor paper tuck & felt landing pop (pink-noise slide + 260Hz damped tap) | Created & Imported |
| `SFX_UI_WindowOpenSoft` | Menu / Dialogue Soft Open | 125ms warm paper rustle + rising wooden resonance (replaces harsh 8.2kHz click) | Created & Imported |
| `SFX_Sun_PotBoil` | Stove Pot Simmer (Loop) | 4.0s seamless bubbling water simmer (stochastic sine-burst bubble pop model 450-1300Hz + warm low rumble) | Created & Imported |
| `SFX_Snow_RollLoop` | Snowball Roll Texture (Loop) | 3.5s seamless snowball powder crunch (filtered noise modulated by 1.8Hz rotational cadence) | Created & Imported |
| `SFX_Wind_WaterLeak` | Bilge Water Inrush (Loop) | 3.6s seamless hydrodynamic water inrush (3-stage moving formant liquid turbulence + filtered splash bursts) | Created & Imported |
| `SFX_Sun_AmbDay` | Sun Chapter Daytime Ambience (Loop) | 6.0s seamless warm daytime breeze & rustling leaves (pure ambient bed; birds spawned dynamically) | Created & Imported |
| `SFX_Sun_AmbCrickets` | Sun Chapter Evening Ambience (Loop) | 6.0s seamless pastoral ambience (3-voice cricket chirps; crossfades in as sun sets across story stages) | Created & Imported |
| `SFX_Bird_Chirp_01~05` | Daytime Dynamic Bird Chirps (One-shot) | 5 distinct acoustic bird chirps (2.2kHz-4.5kHz harmonic sweeps & trills, randomly spatialized around player) | Created & Imported |
| `SFX_Snow_WinterWind` | Snow Chapter Ambience (Loop) | 6.0s seamless winter wind (slow LFO-modulated resonant bandpass sweeps at 200-600Hz, peaceful atmosphere) | Created & Imported |
| `SFX_Wind_AmbStorm` | Wind Chapter Storm Ambience (Loop) | 6.0s seamless ocean storm (40-120Hz deep ocean surge + wave crest swells + ship rigging whistle at 920-1070Hz) | Created & Imported |
| `SA_WorldDefault` | 3D World Sound Attenuation | Sphere 200cm inner radius, 1200cm falloff, 3D binaural spatialization listener override on player pawn | Created & Configured |

---

## 5. Unreal Engine Template Content

- **Author**: Epic Games
- **Source**: Unreal Engine 5.8 Third Person project template, included when the project was created
- **License**: Unreal Engine EULA
- **Location**: `Content/Characters/`, `Content/Input/`, `Content/LevelPrototyping/`, `Content/ThirdPerson/`, `Content/Variant_Combat/`, `Content/Variant_Platforming/`, `Content/Variant_SideScrolling/`

---

## 6. Third-Party Fonts

### 6.1 Fredoka

- **Author**: The Fredoka Project Authors (Copyright 2016)
- **Source**: [hafontia-zz/Fredoka-One](https://github.com/hafontia-zz/Fredoka-One), static `Fredoka-Regular.ttf` and `Fredoka-SemiBold.ttf` from `fonts/ttf/` (the same family is on Google Fonts)
- **License**: SIL Open Font License 1.1
- **Location**: `Content/Fredoka/`
- **Use**: All in-game UI text

---

## 7. Tools Used

- **Unreal Engine 5.8**: Core game engine and runtime.
- **Blender 4.5.3 / Auto-Rig Pro 3.79**: Character and prop modeling, skeletal rigging and export to Unreal.
- **Claude Code**: AI coding agent for C++ gameplay code, editor changes through MCP, and animation retargeting scripts.
- **Unreal MCP (Model Context Protocol)**: Lets the AI agent inspect and edit the open Unreal Editor (`.mcp.json`).
- **Suno (Pro, v6)**: Background music (see section 3).
- **Python**: Scripts that generate source meshes, such as `SourceData/Wind/gen_wind_sea_grid.py`.

---

## 8. To Be Confirmed

- **Audacity / REAPER**: Listed as audio editing tools in an earlier version of this record, but no commit or document confirms they were used.
- **Tool behind section 4**: The commits that added these sound effects do not name the tool or service that generated them.
- **Other AI tools**: `AGENTS.md` holds rules for AI agents in general; whether agents other than Claude Code were used is not recorded.
- **Suno license terms**: The terms that apply to tracks generated on the Pro plan have not been checked.
