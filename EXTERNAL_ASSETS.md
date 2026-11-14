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

## 2. Tools Used

- **Unreal Engine 5.8**: Core game engine and runtime.
- **Blender 4.x / Auto-Rig Pro**: 3D character and prop modeling, skeletal rigging.
- **Audacity / REAPER**: Audio trimming, normalisation, and format conversions.
