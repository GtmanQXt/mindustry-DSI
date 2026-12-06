#!/usr/bin/env python3
"""
Mindustry DSi - convert the original Mindustry sprites to DS tile data.

Reads the PNGs from core/assets-raw/sprites (art from the original Mindustry
project, https://github.com/Anuken/Mindustry, GPLv3), composes them the way
the game draws them, scales them from 32 px per tile to the DS's 16 px per
tile, builds one shared 256-colour palette and writes:

    dsi/source/nds/sprites.c
    dsi/source/nds/sprites.h

Usage (from the repository root, needs Pillow):
    python3 dsi/tools/convert_sprites.py

This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
"""
import math
import os
import sys

from PIL import Image, ImageDraw

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SPRITES = os.path.join(ROOT, "core", "assets-raw", "sprites")
OUT_DIR = os.path.join(ROOT, "dsi", "source", "nds")

# Must match the enums in dsi/source/core/content.h
FLOORS = ["stone", "sand-floor", "darksand"]          # FloorId (with variants and ores)
LIQUID_FLOORS = ["shallow-water", "deep-water", "tar", "sand-water", "darksand-water"]   # the FloorIds after them
HOT_FLOORS = ["basalt", "hotrock", "magmarock", "snow", "ice", "moss"]   # then these, with variants and no ores
ROCKS = ["stone-wall", "snow-wall", "ice-wall", "spore-wall", "dune-wall"]   # ROCK_* styles, 2 variants each
LIQUIDS = ["water", "slag", "oil", "cryofluid"]       # LiquidId 1..4
LIQUID_COLORS = ["596ab8", "ffa166", "313131", "6ecdec"]   # Liquids.java
BOULDERS = ["boulder", "snow-boulder", "sand-boulder", "basalt-boulder"]   # BoulderId
ORES = [None, "ore-copper", "ore-lead", "ore-coal", "ore-titanium", "ore-thorium", "ore-scrap"]   # OreId
ITEMS = ["copper", "lead", "sand", "coal", "graphite", "silicon",
         "titanium", "thorium", "plastanium", "phase-fabric", "pyratite",
         "metaglass", "scrap", "spore-pod", "blast-compound", "surge-alloy"]  # ItemId 1..16
ITEM_COLORS = {"copper": "d99d73", "lead": "8c7fa9", "sand": "f7cba4",
               "coal": "272727", "graphite": "b2c6d2", "silicon": "53565c",
               "titanium": "8da1e3", "thorium": "f9a3c7", "plastanium": "cbd97f",
               "phase-fabric": "f4ba6e", "pyratite": "ffaa5f", "metaglass": "ebeef5",
               "scrap": "777777", "spore-pod": "7457ce", "blast-compound": "ff795e",
               "surge-alloy": "f3e979"}  # Items.java

# Blocks drawn from their sprites with no special code: (BlockId name,
# sprite, size, variants). A variant is a list of layers (sprite names, or
# (name, tint)); "item" variants are one per item (the layer tinted with the
# item's colour), like the sorter. Must match gfx.c (generic_blocks).
TEAM_SHARDED = "ffd37f"                               # Team.java
BATTERY_LIGHT = ("f8c266", "fb9567")   # Battery.emptyLightColor, fullLightColor
GENERIC = [
    ("TITANIUM_WALL", 1, [["titanium-wall"]]),
    ("TITANIUM_WALL_LARGE", 2, [["titanium-wall-large"]]),
    ("PLASTANIUM_WALL", 1, [["plastanium-wall"]]),
    ("PLASTANIUM_WALL_LARGE", 2, [["plastanium-wall-large"]]),
    ("THORIUM_WALL", 1, [["thorium-wall"]]),
    ("THORIUM_WALL_LARGE", 2, [["thorium-wall-large"]]),
    ("PHASE_WALL", 1, [["phase-wall"]]),
    ("PHASE_WALL_LARGE", 2, [["phase-wall-large"]]),
    ("SURGE_WALL", 1, [["surge-wall"]]),
    ("SURGE_WALL_LARGE", 2, [["surge-wall-large"]]),
    ("DOOR", 1, [["door"], ["door-open"]]),
    ("DOOR_LARGE", 2, [["door-large"], ["door-large-open"]]),
    ("MENDER", 1, [["mender"], ["mender", "mender-top"]]),
    ("MEND_PROJECTOR", 2, [["mend-projector"], ["mend-projector", "mend-projector-top"]]),
    ("OVERDRIVE_PROJECTOR", 2, [["overdrive-projector"], ["overdrive-projector", "overdrive-projector-top"]]),
    ("FORCE_PROJECTOR", 3, [["force-projector", ("force-projector-team", TEAM_SHARDED)],
                            ["force-projector", ("force-projector-team", TEAM_SHARDED), "force-projector-top"]]),
    ("SHOCK_MINE", 1, [["shock-mine", ("shock-mine-team-top", TEAM_SHARDED)]]),
    ("CONTAINER", 2, [["container", ("container-team", TEAM_SHARDED)]]),
    ("VAULT", 3, [["vault", ("vault-team", TEAM_SHARDED)]]),
    ("UNLOADER", 1, "item:unloader:unloader-center"),
    ("INVERTED_SORTER", 1, "item:inverted-sorter:"),
    ("KILN", 2, [["kiln"], ["kiln", "kiln-top"]]),
    ("PULVERIZER", 1, [["pulverizer", "pulverizer-rotator", "pulverizer-top"]]),
    ("SURGE_SMELTER", 3, [["surge-smelter"], ["surge-smelter", "surge-smelter-top"]]),
    ("BLAST_MIXER", 2, [["blast-mixer"]]),
    ("INCINERATOR", 1, [["incinerator"]]),
    ("SILICON_CRUCIBLE", 3, [["silicon-crucible"], ["silicon-crucible", "silicon-crucible-top"]]),
    ("SOLAR_PANEL", 1, [["solar-panel"]]),
    ("LARGE_SOLAR_PANEL", 3, [["solar-panel-large"]]),
    ("BATTERY", 1, [["battery", ("battery-top", BATTERY_LIGHT[0])], ["battery", ("battery-top", BATTERY_LIGHT[1])]]),
    ("BATTERY_LARGE", 3, [["battery-large", ("battery-large-top", BATTERY_LIGHT[0])],
                          ["battery-large", ("battery-large-top", BATTERY_LIGHT[1])]]),
    ("POWER_NODE_LARGE", 2, [["power-node-large"]]),
    ("SURGE_TOWER", 2, [["surge-tower"]]),
    ("RTG_GENERATOR", 2, [["rtg-generator"], ["rtg-generator", "rtg-generator-top"]]),
    # liquids: variant = LiquidId held (0 empty) unless said otherwise
    ("MECHANICAL_PUMP", 1, "liquid:mechanical-pump"),
    ("ROTARY_PUMP", 2, "liquid:rotary-pump"),
    ("IMPULSE_PUMP", 3, "liquid:impulse-pump"),
    ("CONDUIT", 1, "conduit:conduit-top-0"),            # variant = liquid * 4 + rotation
    ("PULSE_CONDUIT", 1, "conduit:pulse-conduit-top-0"),
    ("PLATED_CONDUIT", 1, "conduit:plated-conduit-top-0"),
    ("LIQUID_ROUTER", 1, "tank:liquid-router"),
    ("LIQUID_CONTAINER", 2, "tank:liquid-container"),
    ("LIQUID_TANK", 3, "tank:liquid-tank"),
    ("LIQUID_JUNCTION", 1, [["liquid-junction"]]),
    ("BRIDGE_CONDUIT", 1, "bridge:bridge-conduit"),     # variant: 0 alone, 1 + dir of the end piece
    ("PHASE_CONDUIT", 1, "bridge:phase-conduit"),
    # the others: 0 idle, 1 working (with their liquid)
    ("WATER_EXTRACTOR", 2, [["water-extractor", "water-extractor-rotator", "water-extractor-top"],
                            ["water-extractor", ("water-extractor-liquid", LIQUID_COLORS[0]), "water-extractor-rotator",
                             "water-extractor-top"]]),
    ("CULTIVATOR", 2, [["cultivator-bottom", "cultivator", "cultivator-top"],
                       ["cultivator-bottom", ("#fill", LIQUID_COLORS[0], 6), ("cultivator-middle", "7457ce"), "cultivator",
                        "cultivator-top"]]),
    ("OIL_EXTRACTOR", 3, [["oil-extractor", "oil-extractor-rotator", "oil-extractor-top"],
                          ["oil-extractor", ("oil-extractor-liquid", LIQUID_COLORS[2]), "oil-extractor-rotator",
                           "oil-extractor-top"]]),
    ("SPORE_PRESS", 2, [["spore-press-bottom", "spore-press-piston-icon", "spore-press", "spore-press-top"],
                        ["spore-press-bottom", "spore-press-piston0", ("spore-press-liquid", LIQUID_COLORS[2]), "spore-press",
                         "spore-press-top"]]),
    ("MELTER", 1, [["melter-bottom", "melter"], ["melter-bottom", ("#fill", LIQUID_COLORS[1], 4), "melter"]]),
    ("SEPARATOR", 2, [["separator-bottom", "separator-spinner", "separator"],
                      ["separator-bottom", ("#fill", LIQUID_COLORS[1], 6), "separator-spinner", "separator"]]),
    ("DISASSEMBLER", 3, [["disassembler-bottom", "disassembler-spinner", "disassembler"],
                         ["disassembler-bottom", ("#fill", LIQUID_COLORS[1], 8), "disassembler-spinner", "disassembler"]]),
    ("CRYOFLUID_MIXER", 2, [["cryofluid-mixer-bottom", "cryofluid-mixer"],
                            ["cryofluid-mixer-bottom", ("#fill", LIQUID_COLORS[3], 6), "cryofluid-mixer"]]),
    ("COAL_CENTRIFUGE", 2, [["coal-centrifuge"]]),
    ("STEAM_GENERATOR", 2, [["steam-generator", "steam-generator-turbine", "steam-generator-cap"],
                            ["steam-generator", ("steam-generator-liquid", LIQUID_COLORS[0]), "steam-generator-turbine",
                             "steam-generator-cap"]]),
    ("DIFFERENTIAL_GENERATOR", 3, [["differential-generator"],
                                   ["differential-generator", ("differential-generator-liquid", LIQUID_COLORS[3]),
                                    ("differential-generator-top", LIQUID_COLORS[3])]]),
    # NuclearReactor.draw(): heat turns it red, the top shows the coolant;
    # variant = coolant + 2 * hot
    ("THORIUM_REACTOR", 3, [["thorium-reactor"],
                            ["thorium-reactor", ("thorium-reactor-top", LIQUID_COLORS[3])],
                            ["thorium-reactor", ("#fill", "ff1a1a", 0, 110), ("thorium-reactor-lights", "ff1a1a")],
                            ["thorium-reactor", ("#fill", "ff1a1a", 0, 110), ("thorium-reactor-top", LIQUID_COLORS[3]),
                             ("thorium-reactor-lights", "ff1a1a")]]),
    # UnitFactory.draw(), Reconstructor.draw(): variant = rotation (the
    # side the unit leaves by)
    ("GROUND_FACTORY", 3, "unit:ground-factory:factory"),
    ("AIR_FACTORY", 3, "unit:air-factory:factory"),
    ("ADDITIVE_RECONSTRUCTOR", 3, "unit:additive-reconstructor:reconstructor"),
    ("MULTIPLICATIVE_RECONSTRUCTOR", 5, "unit:multiplicative-reconstructor:reconstructor"),
    ("DISTRIBUTOR", 2, [["distributor"]]),
    # ArmoredConveyor: the conveyor's frame 0 (not animated, to keep the
    # fixed tile set small); variant = shape (CONVEYOR_SHAPES) * 4 + rotation
    ("ARMORED_CONVEYOR", 1, "conveyor:armored-conveyor"),
    ("PHASE_CONVEYOR", 1, "bridge:phase-conveyor"),
    ("MULTI_PRESS", 3, [["multi-press"]]),
    ("OVERDRIVE_DOME", 3, [["overdrive-dome"], ["overdrive-dome", "overdrive-dome-top"]]),
    # Drill.draw() without turning the rotator; the item region in the marker
    ("BLAST_DRILL", 4, "drill:blast-drill:drill-item-4"),
    # ImpactReactor.draw(): bottom, the plasma (plasma1 ffd06b to plasma2
    # ff361b) while warm, the block; variant = warm
    ("IMPACT_REACTOR", 4, [["impact-reactor-bottom", "impact-reactor"],
                           ["impact-reactor-bottom", ("impact-reactor-plasma-0", "ffd06b"),
                            ("impact-reactor-plasma-1", "ffa043"), ("impact-reactor-plasma-2", "ff6b2f"),
                            ("impact-reactor-plasma-3", "ff361b"), "impact-reactor"]]),
    ("REPAIR_POINT", 1, [["repair-point-base"]]),    # the head is a sprite
    ("DIODE", 1, "rotated:diode:diode-arrow"),       # variant = rotation
    # StackConveyor.drawCached(): the state's region, then an edge on each
    # side that does not join; variant = (state * 4 + rotation) * 16 + the
    # sides joined (bit i: relative direction i)
    ("PLASTANIUM_CONVEYOR", 1, "stack:plastanium-conveyor"),
    # MassDriver.draw(): the base, the head turned (DRIVER_ANGLES steps
    # counterclockwise from up, its rotation when built, so the first one is
    # the icon); variant = angle step
    ("MASS_DRIVER", 3, "driver:mass-driver"),
    ("CORE_FOUNDATION", 4, [["core-foundation", ("core-foundation-team", TEAM_SHARDED)]]),
    ("CORE_NUCLEUS", 5, [["core-nucleus", ("core-nucleus-team", TEAM_SHARDED)]]),
    ("THERMAL_GENERATOR", 2, [["thermal-generator"]]),
    # Wall.variants: one picked by position
    ("SCRAP_WALL", 1, [[f"scrap-wall{v}"] for v in range(1, 6)]),
    ("SCRAP_WALL_LARGE", 2, [[f"scrap-wall-large{v}"] for v in range(1, 5)]),
    ("SCRAP_WALL_HUGE", 3, [[f"scrap-wall-huge{v}"] for v in range(1, 4)]),
    ("SCRAP_WALL_GIGANTIC", 4, [["scrap-wall-gigantic"]]),
    ("EXPONENTIAL_RECONSTRUCTOR", 7, "unit:exponential-reconstructor:reconstructor"),
    ("TETRATIVE_RECONSTRUCTOR", 9, "unit:tetrative-reconstructor:reconstructor"),
    ("NAVAL_FACTORY", 3, "unit:naval-factory:factory"),
    # PayloadConveyor.draw(): the block, its top turned (the edges of the
    # sides are left out); PayloadRouter: the top turned, then the over
    # region; variant = rotation
    ("PAYLOAD_CONVEYOR", 3, "rotated:payload-conveyor:payload-conveyor-top"),
    ("PAYLOAD_ROUTER", 3, "rotated:payload-router:payload-router-top:payload-router-over"),
    ("ADVANCED_LAUNCH_PAD", 4, [["advanced-launch-pad"], ["advanced-launch-pad", "advanced-launch-pad-pod"]]),
    ("LANDING_PAD", 4, [["landing-pad"]]),
    ("INTERPLANETARY_ACCELERATOR", 7, [["interplanetary-accelerator"]]),
    # logic blocks: SwitchBlock (variant = on), the illuminator's top while
    # lit (variant = lit; its colour is the light's), the rest one picture
    ("MESSAGE", 1, [["message"]]),
    ("SWITCH", 1, [["switch"], ["switch-on"]]),
    ("MICRO_PROCESSOR", 1, [["micro-processor"]]),
    ("LOGIC_PROCESSOR", 2, [["logic-processor"]]),
    ("HYPER_PROCESSOR", 3, [["hyper-processor"]]),
    ("MEMORY_CELL", 1, [["memory-cell"]]),
    ("MEMORY_BANK", 2, [["memory-bank"]]),
    ("LOGIC_DISPLAY", 3, [["logic-display"]]),
    ("LARGE_LOGIC_DISPLAY", 6, [["large-logic-display"]]),
    ("TILE_LOGIC_DISPLAY", 1, [["tile-logic-display"]]),
    ("ILLUMINATOR", 1, [["illuminator"], ["illuminator", "illuminator-top"]]),
]
DRIVER_ANGLES = 16
# Drills (sprite, size, item region): the item region is drawn in the marker
# colour (palette entry SPR_PAL_MARKER), which an extended palette per item
# turns into that item's colour on the DS
DRILLS = [("mechanical-drill", 2, "drill-item-2"), ("pneumatic-drill", 2, "drill-item-2"),
          ("laser-drill", 3, "drill-item-3")]
MARKER = (255, 0, 255)
# Conveyor pieces (Autotiler): (sprite index, mirrored across the belt)
CONVEYOR_SHAPES = [(0, False), (1, False), (1, True), (2, False), (2, True), (3, False), (4, False)]
FLOOR_VARIANTS = 3
CONVEYOR_FRAMES = 4
DRILL_FRAMES = 8                                      # rotator: 8 steps over 90 degrees

# Bullets in BulletTypeId order (content.h): (kind, front, back, width, height)
# with sizes in world units. Colours from Pal.java; kinds: "basic" (bullet
# sprite), "shell" (flak / artillery), "missile", "flame" (scorch: drawn as
# a flame puff), "bolt" (the alpha's LaserBoltBulletType, drawn separately)
BULLETS = [("basic", "eac1a8", "d39169", 7, 9),     # duo copper: copperAmmoFront / Back
           ("basic", "dae1ee", "7d89d8", 9, 12),    # duo graphite: graphiteAmmo
           ("basic", "fff8e8", "f9c27a", 7, 9),     # dagger: bulletYellow (default)
           ("basic", "fff8e8", "f9c27a", 7, 9),     # flare
           ("basic", "999ba0", "707594", 7, 9),     # duo silicon: siliconAmmo
           ("bolt", "ffd27e", None, 0, 0),          # alpha: Pal.yellowBoltFront
           ("shell", "fff8e8", "f9c27a", 6, 8),     # scatter lead flak
           ("shell", "dae1ee", "7d89d8", 11, 11),   # hail graphite
           ("shell", "999ba0", "707594", 11, 11),   # hail silicon
           ("shell", "f8ad42", "f68021", 11, 11),   # hail pyratite: lightishOrange / lightOrange
           ("flame", "ffdd55", "db401c", 7, 7),     # scorch coal: lightFlame / darkFlame
           ("flame", "ffb855", "db661c", 7, 7),     # scorch pyratite: lightPyraFlame / darkPyraFlame
           ("basic", "eac1a8", "d39169", 8, 10),    # salvo copper
           ("basic", "dae1ee", "7d89d8", 10, 13),   # salvo graphite
           ("basic", "f8ad42", "f68021", 8, 10),    # salvo pyratite
           ("basic", "999ba0", "707594", 8, 10),    # salvo silicon
           ("basic", "ffffff", "f595be", 9, 12),    # salvo thorium: thoriumAmmo
           ("shell", "dae1ee", "7d89d8", 11, 11),   # ripple graphite
           ("shell", "999ba0", "707594", 11, 11),   # ripple silicon
           ("shell", "f8ad42", "f68021", 11, 11),   # ripple pyratite
           ("shell", "fffac6", "d8d97f", 13, 13),   # ripple plastanium: plastaniumFront / Back
           ("basic", "fffac6", "d8d97f", 6, 6),     # its fragments
           ("missile", "f8ad42", "f68021", 8, 8),   # swarmer pyratite missile
           ("shell", "fffac6", "d8d97f", 8, 10),    # cyclone plastanium flak
           ("basic", "fffac6", "d8d97f", 6, 6)] + \
          [("liquid", c, None, 5, 5) for c in LIQUID_COLORS] + \
          [("liquid", c, None, 7, 7) for c in LIQUID_COLORS] + \
          [("flame", "ffdd55", "db401c", 7, 7),    # mace: lightFlame / darkFlame
           ("shell", "fff8e8", "f9c27a", 11, 11),  # fortress: ArtilleryBulletType
           ("bolt", "98ffa9", None, 0, 0),         # nova: LaserBoltBulletType, Pal.heal
           ("liquid", "ffa166", None, 6, 6),       # atrax: slag
           ("shell", "fff8e8", "f9c27a", 10, 14),  # horizon: BombBulletType
           ("missile", "fff8e8", "f9c27a", 8, 8),  # zenith
           ("missile", "ffffff", "98ffa9", 8, 8),  # poly: heal missile
           ("bolt", "98ffa9", None, 0, 0),         # mega
           ("bolt", "98ffa9", None, 0, 0),         # mega, the small gun
           ("basic", "dae1ee", "7d89d8", 15, 21),  # spectre graphite
           ("basic", "ffffff", "f595be", 16, 23),  # spectre thorium
           ("basic", "f8ad42", "f68021", 16, 21),  # spectre pyratite
           ("basic", "ffffff", "f3e979", 4, 4),    # foreshadow: never drawn (an instant rail)
           ("shell", "fff8e8", "f9c27a", 11, 13),  # mass driver: MassDriverBolt (sprite "shell")
           ("bolt", "ffd27e", None, 0, 0),         # beta: as the alpha's
           ("bolt", "ffd27e", None, 0, 0),         # gamma
           ("basic", "fff8e8", "f9c27a", 11, 20),  # scepter (Pal.bulletYellow / bulletYellowBack)
           ("basic", "fff8e8", "f9c27a", 5, 20),   # scepter mounts (4.5 x 35, shorter here)
           ("shell", "bf92f9", "6d56bf", 12, 12),  # arkyid: Pal.sapBullet / sapBulletBack
           ("missile", "fff8e8", "f9c27a", 8, 8),  # antumbra
           ("basic", "fff8e8", "f9c27a", 12, 18),  # antumbra
           ("shell", "ffffff", "98ffa9", 12, 12),  # quad: large-bomb, Pal.heal
           ("basic", "fff8e8", "f9c27a", 12, 22),  # reign (14 x 33, shorter here)
           ("basic", "fff8e8", "f9c27a", 8, 8),    # its fragments
           ("shell", "bf92f9", "6d56bf", 14, 14),  # toxopid cannon: Pal.sapBullet / sapBulletBack
           ("shell", "bf92f9", "6d56bf", 11, 11),  # its fragments
           ("shell", "fff8e8", "f9c27a", 8, 10),   # eclipse flak
           ("missile", "fff8e8", "f9c27a", 8, 8),  # risso: bulletYellow / bulletYellowBack
           ("bolt", "98ffa9", None, 0, 0),         # retusa: Pal.heal
           ("shell", "ffffff", "98ffa9", 8, 8)]    # retusa's mines (mine-bullet, Pal.heal)
TEAM_CRUX = "f25555"
UNIT_PX = 32       # sprite canvas for units / turret heads (rotated by the DS hardware)
# Units in UnitTypeId order (content.h), at rest and facing up, in the
# sharded colours (the DS swaps them for crux ones with a palette):
# (name, canvas px on the DS, kind, weapons, cell). kind: "mech" (legs,
# base, body: MechUnit), "legs" (legs around the body: LegsUnit, n legs),
# "air" (body). Weapons: (sprite, x, y) in world units, mirrored, under the
# body for mechs and legs (top = false), over it for flyers.
UNITS = [("dagger", 32, "mech", [("large-weapon", 4, 2)], False),
         ("crawler", 32, "mech", [], True),
         ("flare", 32, "air", [], False),
         ("alpha", 32, "air-under", [("small-basic-weapon", 2.75, 1)], True),
         ("mace", 32, "mech", [("flamethrower", 5, 0)], True),
         ("fortress", 32, "mech", [("artillery", 9, 1)], True),
         ("nova", 32, "mech", [("heal-weapon", 4.5, 2)], True),
         ("pulsar", 32, "mech", [("heal-shotgun-weapon", 5, 3)], True),
         ("quasar", 64, "mech", [("beam-weapon", 6.5, 4)], True),
         ("atrax", 32, "legs4", [("atrax-weapon", 7, 0)], True),
         ("spiroct", 64, "legs6", [("spiroct-weapon", 8.5, 2.5), ("mount-purple-weapon", 4, 3)], True),
         ("horizon", 32, "air", [], True),
         ("zenith", 64, "air", [("zenith-missiles", 7, -2)], True),
         ("mono", 32, "air", [], True),
         ("poly", 32, "air", [("poly-weapon", 3.75, -2.5)], True),
         ("mega", 64, "air", [("heal-weapon-mount", 8, -6), ("heal-weapon-mount", 4, 5)], True),
         ("beta", 32, "air-under", [("small-mount-weapon", 3, 1)], True),
         ("gamma", 32, "air-under", [("small-mount-weapon", 1, 2)], True),
         # tier 4: 128 px, drawn with four 64x64 hardware sprites
         ("scepter", 128, "mech", [("scepter-weapon", 16, 1), ("scepter-mount", 8.5, 6), ("scepter-mount", 8.5, -7)], True),
         ("vela", 128, "mech", [("repair-beam-weapon-center-large", 11, -7.5)], True),
         ("arkyid", 128, "legs6", [("spiroct-weapon", 4, 8), ("spiroct-weapon", 9, 6), ("spiroct-weapon", 14, 0),
                                   ("large-purple-mount", 9, -7)], True),
         ("antumbra", 128, "air", [("missiles-mount", 17, 8), ("missiles-mount", 17, -8), ("large-bullet-mount", 10, 2)],
          True),
         ("quad", 128, "air", [], True),
         # tier 5: eclipse and oct are bigger than 128 px at half size, so
         # they are drawn smaller (the last value: their scale)
         ("reign", 128, "mech", [("reign-weapon", 21.5, 1)], True),
         ("corvus", 128, "legs4", [], True),
         ("toxopid", 128, "legs8", [("large-purple-mount", 11, -5, True), ("toxopid-cannon", 0, -14, True)], True, 0.8),
         ("eclipse", 128, "air", [("large-laser-mount", 18, 5), ("large-artillery", 11, 27),
                                  ("large-artillery", 20, -13)], True, 0.75),
         ("oct", 128, "air", [], True, 0.62),
         # naval: the body with its weapons over it
         ("risso", 32, "air", [("mount-weapon", 4, 1.5), ("missiles-mount", 0, -5)], True),
         ("retusa", 32, "air", [("retusa-weapon", 4.5, -3.5), ("repair-beam-weapon-center", 0, -5.5)], True)]
# rotating turret heads: 32x32 sprites (1x1 and 2x2 turrets), 64x64 (3x3)
HEADS32 = ["duo", "scatter", "hail", "scorch", "arc", "lancer", "parallax", "segment", "salvo", "swarmer", "wave",
           "repair-point", "repair-turret"]
HEADS64 = ["ripple", "fuse", "cyclone", "tsunami", "spectre", "meltdown", "foreshadow"]
# beams (BeamKind in world.h), drawn as 32 px pieces of a vertical line:
# (core colour, edge colour, core width, edge width) in pixels
BEAMS = [("ffffff", "a9d8ff", 1, 3),   # arc: LightningBulletType, Pal.lancerLaser
         ("ffffff", "a9d8ff", 3, 7),   # lancer: LaserBulletType, lancerLaser and white
         ("ffffff", "a9d8ff", 1, 3),   # fuse: ShrapnelBulletType, white to lancerLaser
         ("ffffff", "c0c0c0", 1, 2),   # parallax: TractorBeamTurret, white
         ("ffffff", "ffd37f", 1, 2),   # segment: PointDefenseTurret
         ("bf92f9", "6d5099", 1, 3),   # spiroct: SapBulletType, Pal.sapBullet / sapBulletBack
         ("ffffff", "98ffa9", 3, 7),   # quasar: LaserBulletType, Pal.heal
         ("ffffff", "98ffa9", 1, 3),   # pulsar: LightningBulletType, Pal.heal
         ("ffffff", "ff9c5a", 4, 9),   # meltdown: ContinuousLaserBulletType, white inside ff9c5a / ec7458
         ("ffffff", "f3e979", 1, 4),   # foreshadow: RailBulletType (its trail)
         ("ffffff", "98ffa9", 1, 3),   # repair point: laserTopColor inside laserColor (like the pulsar's)
         ("ffffff", "ffd37f", 1, 2)]   # builders: Pal.accent (like the segment's)
BULLET_PX = 16

# Reserved palette entries used by code-drawn graphics (cursor).
RESERVED = [
    (0, 0, 0),          # 0 transparent
    (124, 242, 124),    # 1 cursor ok
    (255, 85, 85),      # 2 cursor bad
    (255, 255, 255),    # 3 white
    (217, 157, 115),    # 4 marker: a drill's item region (copper unless an extended palette says otherwise)
    (40, 40, 48),       # 5 toolbar icon background (set at run time)
    (40, 40, 48),       # 6 toolbar icon frame (set at run time)
    # team colours of the unit sprites (drawn as sharded): an extended
    # sprite palette on the DS turns them into crux ones (TEAM_COLORS)
    (255, 166, 101),    # 7 ffa665
    (208, 107, 83),     # 8 d06b53
    (255, 211, 127),    # 9 ffd37f: Team.sharded, the cell
    (220, 163, 98),     # 10 the cell's darker shade (dcc6c6 tinted)
]
MAX_COLORS = 256 - len(RESERVED)
SPR_PAL_MARKER = 4
SPR_PAL_TEAM = 7
TEAM_INDEX = {RESERVED[i]: i for i in range(SPR_PAL_TEAM, SPR_PAL_TEAM + 4)}
# the same four for Team.crux
TEAM_CRUX_COLORS = [(0xf2, 0x55, 0x55), (0xa0, 0x45, 0x53), (0xf2, 0x55, 0x55), (0xbb, 0x41, 0x41)]


def load(path):
    full = os.path.join(SPRITES, path + ".png")
    if not os.path.exists(full):
        sys.exit("falta el sprite: " + full)
    return Image.open(full).convert("RGBA")


def find(name):
    for dirpath, _, files in os.walk(SPRITES):
        if name + ".png" in files:
            return os.path.relpath(os.path.join(dirpath, name), SPRITES)
    sys.exit("no se encontro el sprite " + name)


def hex_rgb(h):
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def tint(img, color):
    """Multiply RGB by a colour, like Draw.color() in the original."""
    r, g, b = hex_rgb(color)
    px = img.load()
    out = img.copy()
    po = out.load()
    for y in range(img.size[1]):
        for x in range(img.size[0]):
            pr, pg, pb, pa = px[x, y]
            po[x, y] = (pr * r // 255, pg * g // 255, pb * b // 255, pa)
    return out


def over(base, top):
    out = base.copy()
    if top.size != base.size:   # a smaller layer goes in the middle
        out.alpha_composite(top, ((base.size[0] - top.size[0]) // 2, (base.size[1] - top.size[1]) // 2))
    else:
        out.alpha_composite(top)
    return out


def ore_shadow(img):
    """OreBlock.createIcons(): under each chunk of ore, a shadow (black at
    0.3) where the chunk is width / 8 - 1 pixels higher up"""
    out = img.copy()
    off = img.size[0] // 8 - 1
    src, dst = img.load(), out.load()
    for y in range(off, img.size[1]):
        for x in range(img.size[0]):
            if src[x, y][3] == 0 and src[x, y - off][3] != 0:
                dst[x, y] = (0, 0, 0, 77)
    return out


def half(img):
    """32 px per tile -> 16 px per tile."""
    return img.resize((img.size[0] // 2, img.size[1] // 2), Image.BOX)


def split16(img):
    """Split an image into 16x16 pieces, row by row."""
    parts = []
    for ty in range(img.size[1] // 16):
        for tx in range(img.size[0] // 16):
            parts.append(img.crop((tx * 16, ty * 16, tx * 16 + 16, ty * 16 + 16)))
    return parts


# --------------------------------------------------------------------------
# Compose every picture (RGBA, 16x16 or 8x8)
# --------------------------------------------------------------------------

def liquid_fill(size, color, pad, alpha=217):
    """DrawLiquidTile / drawTiledFrames: the liquid over the inside of the
    block (pad pixels in from the edge)"""
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    img.paste(hex_rgb(color) + (alpha,), (pad, pad, size - pad, size - pad))
    return img


def generic_variants(spec, size=1):
    """The pictures (full size, RGBA) of each variant of a GENERIC entry."""
    px = 32 * size
    if isinstance(spec, str) and spec.startswith("unit:"):
        # the block, its arrows (out; a reconstructor's in from behind),
        # then the top: "factory-top-N" or the reconstructor's own "-top"
        _, name, kind = spec.split(":")
        base, out_arrow = load(find(name)), load(find(f"factory-out-{size}"))
        top = load(find(f"factory-top-{size}" if kind == "factory" else name + "-top"))
        out = []
        for r in range(4):
            img = base
            if kind == "reconstructor":
                img = over(img, load(find(f"factory-in-{size}")).rotate(90 * r))
            out.append(over(over(img, out_arrow.rotate(90 * r)), top))
        return out
    if isinstance(spec, str) and spec.startswith("rotated:"):
        _, name, arrow, *after = spec.split(":")
        base, top = load(find(name)), load(find(arrow))
        out = [over(base, top.rotate(90 * r)) for r in range(4)]
        for extra in after:
            out = [over(img, load(find(extra))) for img in out]
        return out
    if isinstance(spec, str) and spec.startswith("stack:"):
        name = spec.split(":")[1]
        edge = load(find(name + "-edge"))
        out = []
        for state in range(3):
            base = load(find(f"{name}-{state}"))
            for r in range(4):
                for joined in range(16):
                    img = base.rotate(90 * r)
                    for i in range(4):
                        if not joined & (1 << i):
                            img = over(img, edge.rotate(90 * ((r - i) % 4)))
                    out.append(img)
        return out
    if isinstance(spec, str) and spec.startswith("driver:"):
        name = spec.split(":")[1]
        base, head = load(find(name + "-base")), load(find(name))
        # the head points up in its sprite (drawn at rotation - 90)
        return [over(base, head.rotate(360 * k / DRIVER_ANGLES, resample=Image.BICUBIC))
                for k in range(DRIVER_ANGLES)]
    if isinstance(spec, str) and spec.startswith("conveyor:"):
        name = spec.split(":")[1]
        out = []
        for idx, mirror in CONVEYOR_SHAPES:
            img = load(find(f"{name}-{idx}-0"))
            if mirror:
                img = img.transpose(Image.FLIP_TOP_BOTTOM)
            out += [img.rotate(90 * r) for r in range(4)]
        return out
    if isinstance(spec, str) and spec.split(":")[0] in ("liquid", "conduit", "tank", "bridge"):
        kind, name = spec.split(":")
        if kind == "liquid":     # Pump.draw(): the base, then "-liquid" in the liquid's colour
            return [load(find(name))] + [over(load(find(name)), tint(load(find(name + "-liquid")), c))
                                         for c in LIQUID_COLORS]
        if kind == "tank":       # LiquidRouter.draw(): bottom, the liquid, the block
            bottom, top = load(find(name + "-bottom")), load(find(name))
            return [over(bottom, top)] + [over(over(bottom, liquid_fill(px, c, 0)), top) for c in LIQUID_COLORS]
        if kind == "bridge":     # ItemBridge.draw(): the end piece towards the link
            base, end = load(find(name)), load(find(name + "-end"))
            return [base] + [over(base, end.rotate(90 * d)) for d in range(4)]
        # Conduit.draw(): bottom, the liquid (the bottom in its colour), top;
        # only the straight piece, rotated
        bottom, top = load(find("conduit-bottom-0")), load(find(name))
        dark = tint(bottom, "4a4b53")
        out = []
        for c in [None] + LIQUID_COLORS:
            for r in range(4):
                img = dark if c is None else over(dark, tint(bottom, c))
                out.append(over(img, top).rotate(90 * r))
        return out
    if isinstance(spec, str):
        _, base_name, layer = spec.split(":")
        base = load(find(base_name))
        if layer:
            over_img = load(find(layer))
            return [base] + [over(base, tint(over_img, ITEM_COLORS[i])) for i in ITEMS]
        # Sorter.draw(): the item's colour under the sprite; "cross" with none
        out = [over(load(find("cross")), base)]
        for i in ITEMS:
            fill = Image.new("RGBA", base.size, hex_rgb(ITEM_COLORS[i]) + (255,))
            out.append(over(fill, base))
        return out
    out = []
    for layers in spec:
        img = None
        for layer in layers:
            name, col = (layer, None) if isinstance(layer, str) else layer[:2]
            if name == "#fill":
                im = liquid_fill(px, col, layer[2], *layer[3:])
                img = im if img is None else over(img, im)
                continue
            im = load(find(name))
            if col:
                im = tint(im, col)
            img = im if img is None else over(img, im)
        out.append(img)
    return out


def mark_items(img, item_region):
    """Paint a drill's item region in the marker colour."""
    px, ip = img.load(), item_region.load()
    for y in range(img.size[1]):
        for x in range(img.size[0]):
            if ip[x, y][3] >= 128:
                px[x, y] = MARKER + (255,)


def build_generic():
    """Every GENERIC block: list (per block) of variants, each a list of
    16x16 parts in row order."""
    out = []
    for name, size, spec in GENERIC:
        variants = []
        if isinstance(spec, str) and spec.startswith("drill:"):
            _, dname, item_name = spec.split(":")
            img = half(over(over(load(find(dname)), load(find(dname + "-rotator"))), load(find(dname + "-top"))))
            mark_items(img, half(load(find(item_name))))
            out.append([split16(img)])
            continue
        for img in generic_variants(spec, size):
            assert img.size == (32 * size, 32 * size), (name, img.size)
            variants.append(split16(half(img)))
        out.append(variants)
    return out


def ore_layers():
    """Each ore with its shadow (ore_shadow), halved like the floors: the
    chunks where the halved image is opaque, the shadow where it is a
    little dark (white in the second list)"""
    chunks, shadows = [], []
    for o in ORES[1:]:
        cv, sv = [], []
        for v in range(1, FLOOR_VARIANTS + 1):
            img = half(ore_shadow(load(find(f"{o}{v}"))))
            chunk = Image.new("RGBA", img.size, (0, 0, 0, 0))
            shadow = Image.new("RGBA", img.size, (0, 0, 0, 0))
            for y in range(img.size[1]):
                for x in range(img.size[0]):
                    r, g, b, a = img.getpixel((x, y))
                    if a >= 128:
                        chunk.putpixel((x, y), (r, g, b, 255))
                    elif a >= 24:
                        shadow.putpixel((x, y), (255, 255, 255, 255))
            cv.append(chunk)
            sv.append(shadow)
        chunks.append(cv)
        shadows.append(sv)
    return chunks, shadows


def build_images():
    imgs = {}

    floors = []
    for f in FLOORS:
        per_variant = []
        for v in range(1, FLOOR_VARIANTS + 1):
            base = load(find(f"{f}{v}"))
            per_ore = []
            for o in ORES:
                img = base if o is None else over(base, ore_shadow(load(find(f"{o}{v}"))))
                per_ore.append(half(img))
            per_variant.append(per_ore)
        floors.append(per_variant)
    imgs["floor"] = floors
    imgs["liquid_floor"] = [half(load(find(f))) for f in LIQUID_FLOORS]
    imgs["hot_floor"] = [[half(load(find(f"{f}{v}"))) for v in range(1, FLOOR_VARIANTS + 1)] for f in HOT_FLOORS]

    imgs["rock"] = [[half(load(find(f"{r}{v}"))) for v in (1, 2)] for r in ROCKS]
    # boulders (Prop): drawn at the tile centre over the floor, halved and
    # centred in a 32x32 sprite
    imgs["boulder"] = [[centered(half(load(find(f"{b}{v}"))), 32) for v in (1, 2)] for b in BOULDERS]

    conv = []
    for fr in range(CONVEYOR_FRAMES):
        shapes = []
        for idx, mirror in CONVEYOR_SHAPES:
            base = half(load(find(f"conveyor-{idx}-{fr}")))
            if mirror:  # y scale -1 in the original, before rotating
                base = base.transpose(Image.FLIP_TOP_BOTTOM)
            # rotation 0 = right; each step is 90 degrees counter-clockwise
            shapes.append([base.rotate(90 * r) for r in range(4)])
        conv.append(shapes)
    imgs["conveyor"] = conv

    ticonv = []
    for fr in range(CONVEYOR_FRAMES):
        shapes = []
        for idx, mirror in CONVEYOR_SHAPES:
            base = half(load(find(f"titanium-conveyor-{idx}-{fr}")))
            if mirror:
                base = base.transpose(Image.FLIP_TOP_BOTTOM)
            shapes.append([base.rotate(90 * r) for r in range(4)])
        ticonv.append(shapes)
    imgs["ticonveyor"] = ticonv
    imgs["generic"] = build_generic()

    imgs["router"] = half(load(find("router")))
    imgs["junction"] = half(load(find("junction")))
    # Sorter.draw(): the configured item's colour fills the tile under the
    # sorter sprite; with no item the "cross" sprite is shown instead.
    sorter = load(find("sorter"))
    sorters = [half(over(load(find("cross")), sorter))]
    for item in ITEMS:
        fill = Image.new("RGBA", sorter.size, hex_rgb(ITEM_COLORS[item]) + (255,))
        sorters.append(half(over(fill, sorter)))
    imgs["sorter"] = sorters
    imgs["press"] = split16(half(load(find("graphite-press"))))
    imgs["wall_copper"] = half(load(find("copper-wall")))
    imgs["wall_copper_large"] = split16(half(load(find("copper-wall-large"))))

    # ItemBridge.draw(): the base, plus the end piece turned towards the
    # link (rotation 0 = right). Index 0 = unlinked, 1 + dir = end towards dir.
    bridge = load(find("bridge-conveyor"))
    end = load(find("bridge-conveyor-end"))
    imgs["bridge"] = [half(bridge)] + [half(over(bridge, end.rotate(90 * d))) for d in range(4)]
    seg = load(find("bridge-conveyor-bridge"))   # horizontal piece between two bridges
    imgs["bridge_seg"] = [half(seg), half(seg.rotate(90))]
    # the liquid bridges' pieces: bridge conduit, phase conduit
    imgs["lbridge_seg"] = [[half(s), half(s.rotate(90))]
                           for s in (load(find("bridge-conduit-bridge")), load(find("phase-conduit-bridge")),
                                     load(find("phase-conveyor-bridge")))]
    imgs["overflow"] = half(load(find("overflow-gate")))
    imgs["underflow"] = half(load(find("underflow-gate")))
    imgs["power_node"] = half(load(find("power-node")))
    # GenericCrafter / ConsumeGenerator: the "-top" glow shows while working
    smelter = load(find("silicon-smelter"))
    imgs["smelter"] = [split16(half(smelter)), split16(half(over(smelter, load(find("silicon-smelter-top")))))]
    gen = load(find("combustion-generator"))
    imgs["generator"] = [half(gen), half(over(gen, load(find("combustion-generator-top"))))]

    # Drill.draw(): base, rotator (turning), top, then the item region
    # tinted with the dominant item: here in the marker colour
    drills = []
    for name, size, item_name in DRILLS:
        base, rotator, top = load(find(name)), load(find(name + "-rotator")), load(find(name + "-top"))
        item_region = half(load(find(item_name)))
        frames = []
        for fr in range(DRILL_FRAMES):
            img = over(base, rotator.rotate(fr * 90.0 / DRILL_FRAMES, Image.BICUBIC))
            img = half(over(img, top))
            mark_items(img, item_region)
            frames.append(split16(img))
        drills.append(frames)
    imgs["drill"] = drills

    # crafters (GenericCrafter): the plastanium compressor's top glows while
    # working; the phase weaver: bottom, weave, then its body
    imgs["mixer"] = split16(half(load(find("pyratite-mixer"))))
    comp = load(find("plastanium-compressor"))
    imgs["compressor"] = [split16(half(comp)), split16(half(over(comp, load(find("plastanium-compressor-top")))))]
    weave = over(over(load(find("phase-weaver-bottom")), load(find("phase-weaver-weave"))), load(find("phase-weaver")))
    imgs["weaver"] = split16(half(weave))

    core = over(load(find("core-shard")), tint(load(find("core-shard-team")), TEAM_SHARDED))
    imgs["core"] = split16(half(core))

    imgs["items"] = [load(find(f"item-{i}")).resize((8, 8), Image.BOX) for i in ITEMS]
    build_combat(imgs)
    build_effects(imgs)
    return imgs


def recolor(img, mapping):
    out = img.copy()
    px = out.load()
    for y in range(out.size[1]):
        for x in range(out.size[0]):
            r, g, b, a = px[x, y]
            if (r, g, b) in mapping:
                px[x, y] = mapping[(r, g, b)] + (a,)
    return out


def centered(img, size):
    """Paste an image in the middle of a transparent size x size canvas."""
    canvas = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    canvas.alpha_composite(img, ((size - img.size[0]) // 2, (size - img.size[1]) // 2))
    return canvas


def offset(img, dx, dy, size):
    canvas = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    canvas.alpha_composite(img, ((size - img.size[0]) // 2 + dx, (size - img.size[1]) // 2 + dy))
    return canvas


def build_combat(imgs):
    # turret bases (BaseTurret.baseRegion = "block-" + size), shared
    imgs["turret_base"] = [[half(load(find("block-1")))], split16(half(load(find("block-2")))),
                           split16(half(load(find("block-3")))), split16(half(load(find("block-4"))))]
    # Duo head: barrels under the head (DrawTurret parts with under = true);
    # Scatter: the head with its "-mid" part on top (RegionPart, under = false);
    # salvo and cyclone: their "-preview" sprites (head with all its parts)
    duo = over(over(load(find("duo-barrel-l")), load(find("duo-barrel-r"))), load(find("duo")))
    heads = {"duo": duo, "scatter": over(load(find("scatter")), load(find("scatter-mid"))),
             "salvo": load(find("salvo-preview")), "cyclone": load(find("cyclone-preview"))}
    # LiquidTurret: the head, its liquid (water here) and the top
    for n in ("wave", "tsunami"):
        heads[n] = over(over(load(find(n)), tint(load(find(n + "-liquid")), LIQUID_COLORS[0])), load(find(n + "-top")))
    for name in HEADS32 + HEADS64:
        if name not in heads:
            heads[name] = load(find(name))
    imgs["heads32"] = [centered(half(heads[n]), UNIT_PX) for n in HEADS32]
    imgs["heads64"] = [centered(half(heads[n]), 64) for n in HEADS64]
    imgs["spawn"] = half(load(find("spawn")))
    imgs["stack"] = half(load(find("plastanium-conveyor-stack")))

    imgs["units"] = [unit_sprite(*u) for u in UNITS]

    # BasicBulletType.draw(): back region tinted backColor, then front tinted
    # frontColor, both stretched to width x height (here 1.3 px per unit);
    # shells and missiles the same with their own sprites
    sprites = {"basic": (load(find("bullet-back")), load(find("bullet"))),
               "shell": (load(find("shell-back")), load(find("shell"))),
               "missile": (load(find("missile-back")), load(find("missile")))}
    bullets = []
    for kind, fc, bc, wu, hu in BULLETS:
        if kind == "bolt":
            bullets.append(bolt_sprite(fc))
        elif kind == "flame":
            bullets.append(flame_sprite(fc, bc, wu))
        elif kind == "liquid":
            # LiquidBulletType.draw(): a circle of the liquid's colour
            canvas = Image.new("RGBA", (BULLET_PX, BULLET_PX), (0, 0, 0, 0))
            ImageDraw.Draw(canvas).ellipse((8 - wu / 2, 8 - wu / 2, 8 + wu / 2 - 1, 8 + wu / 2 - 1),
                                           fill=hex_rgb(fc) + (255,))
            bullets.append(canvas)
        else:
            back, front = sprites[kind]
            w, h = round(wu * 1.3), round(hu * 1.3)
            b = over(tint(back, bc), tint(front, fc)).resize((w, h), Image.BOX)
            bullets.append(centered(b, BULLET_PX))
    imgs["bullets"] = bullets
    imgs["beams"] = [beam_sprite(*b) for b in BEAMS]


def unit_sprite(name, px, kind, weapons, cell, scale=1.0):
    """UnitType.draw() at rest, 4 px per world unit, then halved (and
    scaled down by `scale` when it does not fit the canvas)."""
    big = int(math.ceil(256 / scale / 2)) * 2
    canvas = Image.new("RGBA", (big, big), (0, 0, 0, 0))

    def put(img, dx=0, dy=0):
        canvas.alpha_composite(img, ((big - img.size[0]) // 2 + int(dx), (big - img.size[1]) // 2 + int(dy)))

    def put_weapons(top):
        # (sprite, x, y[, top]): top = drawn over the body even on the ground
        for wname, wx, wy, *rest in weapons:
            if (bool(rest and rest[0]) or kind == "air") != top:
                continue
            wimg = load(find(wname))
            if wx == 0:   # on the axis: one, not mirrored
                put(wimg, 0, -4 * wy)
                continue
            put(wimg, 4 * wx, -4 * wy)
            put(wimg.transpose(Image.FLIP_LEFT_RIGHT), -4 * wx, -4 * wy)

    if kind == "mech":
        leg = load(find(name + "-leg"))
        put(leg)
        put(leg.transpose(Image.FLIP_LEFT_RIGHT))
        put(load(find(name + "-base")))
    if kind.startswith("legs"):
        # LegsUnit: legs spread around the body, a foot at each end
        n = int(kind[4:])
        leg, foot = load(find(name + "-leg")), load(find(name + "-foot"))
        length = leg.size[0]
        # long legs (toxopid): shortened so the feet stay on the canvas, the
        # feet at half size so they do not bunch up around the body
        if length + foot.size[0] // 2 > big // 2:
            foot = foot.resize((foot.size[0] // 2, foot.size[1] // 2), Image.LANCZOS)
            length = big // 2 - foot.size[0] // 2 - 2
            leg = leg.resize((length, leg.size[1]), Image.LANCZOS)
        angles = {4: [45, 135, 225, 315], 6: [30, 90, 150, 210, 270, 330],
                  8: [22.5 + 45 * k for k in range(8)]}[n]
        for a in angles:
            r = math.radians(a)
            cx, cy = math.cos(r), -math.sin(r)
            put(leg.rotate(a, expand=True), cx * length / 2, cy * length / 2)
            put(foot, cx * length, cy * length)
    put_weapons(False)
    put(load(find(name)))
    put_weapons(True)
    if cell:
        put(tint(load(find(name + "-cell")), TEAM_SHARDED))
    side = int(round(2 * px / scale))
    full = canvas.crop(((big - side) // 2, (big - side) // 2, (big + side) // 2, (big + side) // 2))
    if side != 2 * px:
        full = full.resize((2 * px, 2 * px), Image.LANCZOS)
    return half(full)


def bolt_sprite(color):
    """LaserBoltBulletType.draw(): a yellow line (width 1.5, length 4.5) with
    a white core half as long; drawn a bit larger so it reads on the DS."""
    bolt = Image.new("RGBA", (BULLET_PX, BULLET_PX), (0, 0, 0, 0))
    bp = bolt.load()
    c = BULLET_PX // 2
    for y in range(c - 5, c + 5):
        for x in range(c - 1, c + 2):
            core = abs(x - c + 0.5) < 1 and c - 3 <= y < c + 3
            bp[x, y] = (255, 255, 255, 255) if core else hex_rgb(color) + (255,)
    return bolt


def flame_sprite(light, dark, size):
    """Scorch's bullets are invisible; their Fx.shootSmallFlame puffs show
    instead: a dark flame ring around a light core."""
    img, d = fx_canvas(BULLET_PX)
    c = BULLET_PX / 2
    r = size * 1.3 / 2
    d.ellipse((c - r, c - r, c + r, c + r), fill=hex_rgb(dark) + (255,))
    r *= 0.55
    d.ellipse((c - r, c - r, c + r, c + r), fill=hex_rgb(light) + (255,))
    return img


def beam_sprite(core, edge, core_w, edge_w):
    """A 32 px long piece of a beam, vertical (sprites face up)."""
    img = Image.new("RGBA", (UNIT_PX, UNIT_PX), (0, 0, 0, 0))
    px = img.load()
    c = UNIT_PX / 2
    for y in range(UNIT_PX):
        for x in range(UNIT_PX):
            d = abs(x + 0.5 - c)
            if d <= core_w / 2:
                px[x, y] = hex_rgb(core) + (255,)
            elif d <= edge_w / 2:
                px[x, y] = hex_rgb(edge) + (255,)
    return img


def flatten(obj):
    if isinstance(obj, Image.Image):
        return [obj]
    out = []
    for o in obj:
        out += flatten(o)
    return out


# --------------------------------------------------------------------------
# Palette and conversion
# --------------------------------------------------------------------------

def build_palette(images):
    colors = []
    for im in images:
        raw = im.tobytes()
        for i in range(0, len(raw), 4):
            rgb = (raw[i], raw[i + 1], raw[i + 2])
            if raw[i + 3] >= 128 and rgb != MARKER and rgb not in TEAM_INDEX:
                colors.append((raw[i], raw[i + 1], raw[i + 2]))
    unique = sorted(set(colors))
    if len(unique) <= MAX_COLORS:
        pal = unique
    else:
        strip = Image.new("RGB", (len(colors), 1))
        strip.putdata(colors)
        q = strip.quantize(colors=MAX_COLORS - 1, method=Image.Quantize.MEDIANCUT)
        raw = q.getpalette()[:(MAX_COLORS - 1) * 3]
        # and pure black, for the darkness of walls and of the night
        pal = sorted(set(tuple(raw[i:i + 3]) for i in range(0, len(raw), 3)) | {(0, 0, 0)})
    return RESERVED + pal, len(unique)


def nearest(pal, cache, rgb):
    if rgb in cache:
        return cache[rgb]
    r, g, b = rgb
    best, bi = None, 0
    for i in range(len(RESERVED), len(pal)):
        pr, pg, pb = pal[i]
        d = (pr - r) ** 2 * 3 + (pg - g) ** 2 * 4 + (pb - b) ** 2 * 2
        if best is None or d < best:
            best, bi = d, i
    cache[rgb] = bi
    return bi


def to_indices(im, pal, cache):
    w, h = im.size
    px = im.load()
    out = []
    # 8x8 hardware tiles: TL, TR, BL, BR for 16x16; a single tile for 8x8
    for ty in range(0, h, 8):
        for tx in range(0, w, 8):
            for y in range(8):
                for x in range(8):
                    r, g, b, a = px[tx + x, ty + y]
                    if a < 128:
                        out.append(0)
                    elif (r, g, b) == MARKER:
                        out.append(SPR_PAL_MARKER)
                    elif (r, g, b) in TEAM_INDEX:
                        out.append(TEAM_INDEX[(r, g, b)])
                    else:
                        out.append(nearest(pal, cache, (r, g, b)))
    return out


def bgr15(rgb):
    r, g, b = rgb
    return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)


# --------------------------------------------------------------------------
# C output
# --------------------------------------------------------------------------

HEADER = """/*
 * GENERATED by dsi/tools/convert_sprites.py - do not edit by hand.
 *
 * Pixel data converted from the original Mindustry sprites
 * (core/assets-raw/sprites, https://github.com/Anuken/Mindustry, GPLv3).
 * This file is part of Mindustry DSi, distributed under the GNU GPL v3.0.
 */
"""


def c_init(dims, data, indent=1):
    """Nested brace initializer, so compilers do not warn about flat data."""
    pad = "    " * indent
    if len(dims) == 1:
        rows = [",".join(str(v) for v in data[i:i + 32]) for i in range(0, len(data), 32)]
        return "{\n" + ",\n".join(pad + r for r in rows) + "\n" + "    " * (indent - 1) + "}"
    step = len(data) // dims[0]
    inner = [c_init(dims[1:], data[i:i + step], indent + 1) for i in range(0, len(data), step)]
    return "{\n" + ",\n".join(pad + x for x in inner) + "\n" + "    " * (indent - 1) + "}"


def c_array(name, dims, data):
    d = "".join(f"[{x}]" for x in dims)
    # aligned so the DS can DMA animation frames straight into VRAM
    return f"const uint8_t {name}{d} __attribute__((aligned(4))) = " + c_init(dims, data) + ";\n\n"


# --------------------------------------------------------------------------
# Effects (Fx.java draws them with code; here they are pre-drawn frames)
# --------------------------------------------------------------------------

FX_SCALE = 1.5          # pixels per world unit for effects (sprites are 64 px max)
FX_EXPLOSION_FRAMES = 8
FX_HIT_FRAMES = 4


def lerp_color(stops, t):
    """Color.lerp over several colours, like color(a, b, c, e.fin())."""
    cols = [hex_rgb(c) for c in stops]
    t = max(0.0, min(1.0, t)) * (len(cols) - 1)
    i = min(int(t), len(cols) - 2)
    f = t - i
    return tuple(round(cols[i][k] + (cols[i + 1][k] - cols[i][k]) * f) for k in range(3))


def rand_vectors(seed, n, length):
    """Angles.randLenVectors(): n points at random angles and random
    fractions of `length` (deterministic for a seed)."""
    import random
    r = random.Random(seed)
    out = []
    for _ in range(n):
        ang = r.uniform(0, 2 * math.pi)
        ln = r.uniform(0, 1) * length
        out.append((math.cos(ang) * ln, math.sin(ang) * ln))
    return out


def fx_canvas(size):
    from PIL import ImageDraw
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    return img, ImageDraw.Draw(img)


def fx_explosion():
    """Fx.explosion (30 ticks): a white ring for 7 ticks, grey smoke puffs
    spreading out and shrinking, orange sparks flying outwards."""
    size, frames = 64, []
    c = size / 2
    for f in range(FX_EXPLOSION_FRAMES):
        fin = (f + 0.5) / FX_EXPLOSION_FRAMES
        fout = 1 - fin
        finpow = 1 - (1 - fin) ** 3
        img, d = fx_canvas(size)
        t = fin * 30
        if t < 7:
            i = t / 7
            r = (3 + i * 10) * FX_SCALE
            d.ellipse((c - r, c - r, c + r, c + r), outline=(255, 255, 255, 255),
                      width=max(1, round(3 * (1 - i) * FX_SCALE)))
        for x, y in rand_vectors(1, 6, 2 + 19 * finpow):
            for px, py, rr in ((x, y, fout * 3 + 0.5), (x / 2, y / 2, fout)):
                rr *= FX_SCALE
                if rr < 0.5:
                    continue
                X, Y = c + px * FX_SCALE, c + py * FX_SCALE
                d.ellipse((X - rr, Y - rr, X + rr, Y + rr), fill=(128, 128, 128, 255))
        col = lerp_color(["f6e096", "f68021", "808080"], fin) + (255,)
        for x, y in rand_vectors(2, 8, 1 + 23 * finpow):
            ang = math.atan2(y, x)
            ln = (1 + fout * 3) * FX_SCALE
            X, Y = c + x * FX_SCALE, c + y * FX_SCALE
            d.line((X - math.cos(ang) * ln / 2, Y - math.sin(ang) * ln / 2,
                    X + math.cos(ang) * ln / 2, Y + math.sin(ang) * ln / 2),
                   fill=col, width=max(1, round(1.5 * fout * FX_SCALE)))
        frames.append(img)
    return frames


def fx_hit():
    """Fx.hitBulletSmall (14 ticks): a small ring, then 5 sparks, white to
    orange."""
    size, frames = 16, []
    c = size / 2
    for f in range(FX_HIT_FRAMES):
        fin = (f + 0.5) / FX_HIT_FRAMES
        fout = 1 - fin
        img, d = fx_canvas(size)
        col = lerp_color(["ffffff", "f68021"], fin) + (255,)
        t = fin * 14
        if t < 7:
            r = (t / 7) * 5 * 2 + 1
            d.ellipse((c - r, c - r, c + r, c + r), outline=col, width=1)
        for x, y in rand_vectors(3, 5, fin * 15):
            ang = math.atan2(y, x)
            X, Y = c + x * 0.5, c + y * 0.5
            ln = fout * 3 + 1
            d.line((X, Y, X + math.cos(ang) * ln, Y + math.sin(ang) * ln), fill=col, width=1)
        frames.append(img)
    return frames


def build_effects(imgs):
    imgs["fx_explosion"] = fx_explosion()
    imgs["fx_hit"] = fx_hit()
    # Effect.rubble(): rubble-<size>-0 drawn as a decal tinted Pal.rubble
    rubble = []
    for n in (1, 2, 3):
        img = half(tint(load(find(f"rubble-{n}-0")), "1c1817"))
        rubble.append(split16(img))
    imgs["rubble"] = rubble


# UI icons of the original (core/assets-raw/icons): the block categories in
# Category order (turret, production, distribution, power, defense,
# crafting; this port has no liquid, units, effect or logic blocks), then
# the rotate and tech tree buttons. White shapes: stored as 16x16 masks.
UI_ICONS = ["turret", "production", "distribution", "power", "defense", "crafting", "rotate", "tree",
            # title menu buttons (MenuFragment): continue, new game, campaign, settings, about, quit
            "play", "terrain", "planet", "settings", "info", "exit",
            # Icon.lock: tech tree nodes whose objectives are not complete
            "lock",
            # the HUD's top-left buttons (HudFragment): menu, pause
            "menu", "pause",
            # the other categories (liquid, units, effect, logic: Icon.logic is
            # a font glyph, drawn here as a chip)
            "liquid", "units", "effect", "#logic",
            # the building buttons: undo the last plan, cancel every plan
            "undo", "cancel"]
LOGIC_ICON = ["................",
              "...#..#..#..#...",
              "...#..#..#..#...",
              ".############...",
              ".#..........#...",
              "##..######..###.",
              ".#..#....#..#...",
              ".#..#....#..#...",
              "##..#....#..###.",
              ".#..######..#...",
              ".#..........#...",
              "############....",
              "...#..#..#..#...",
              "...#..#..#..#...",
              "................",
              "................"]

LOGO_W, LOGO_H = 232, 32   # sprites/ui/logo.png (768x107) scaled down


def build_logo():
    """The title logo as four 64x32 sprites (a 256x32 strip, logo centred)."""
    logo = load("ui/logo").resize((LOGO_W, LOGO_H), Image.LANCZOS)
    canvas = Image.new("RGBA", (256, 32), (0, 0, 0, 0))
    canvas.alpha_composite(logo, ((256 - LOGO_W) // 2, 0))
    return [canvas.crop((i * 64, 0, i * 64 + 64, 32)) for i in range(4)]


FRAMES = ["button", "button-over", "button-red", "button-down"]


def nine_patch(name, w, h):
    """sprites/ui/<name>.9.png drawn at w x h (its first row and column mark
    the parts that stretch)."""
    im = Image.open(os.path.join(ROOT, "core", "assets-raw", "sprites", "ui", name + ".9.png")).convert("RGBA")
    iw, ih = im.size
    sx = [x - 1 for x in range(1, iw - 1) if im.getpixel((x, 0))[3] > 0]
    sy = [y - 1 for y in range(1, ih - 1) if im.getpixel((0, y))[3] > 0]
    body = im.crop((1, 1, iw - 1, ih - 1))
    bw, bh = body.size
    x0, x1, y0, y1 = sx[0], sx[-1] + 1, sy[0], sy[-1] + 1
    out = Image.new("RGBA", (w, h))
    right, bottom = bw - x1, bh - y1

    def src_x(x):
        if x < x0:
            return x
        if x >= w - right:
            return x1 + x - (w - right)
        return x0 + (x - x0) * (x1 - x0) // (w - x0 - right)

    def src_y(y):
        if y < y0:
            return y
        if y >= h - bottom:
            return y1 + y - (h - bottom)
        return y0 + (y - y0) * (y1 - y0) // (h - y0 - bottom)

    for y in range(h):
        for x in range(w):
            out.putpixel((x, y), body.getpixel((src_x(x), src_y(y))))
    return out


def build_frames():
    """The original's button textures (Tex.button, buttonOver, buttonRed,
    buttonDown) as 24x24 frames: drawn at 48x48 and halved like every other
    sprite of the port. As 3x3 tiles: corners, edges and middle."""
    return [nine_patch(n, 48, 48).resize((24, 24), Image.NEAREST) for n in FRAMES]


def place_arrow_mask():
    """blocks/extra/place-arrow (96x96, 24 world units: 48 px here), cut to
    the 32x32 around its middle: 2 = the arrow, 1 = its edge (alpha > 40),
    pointing up, row by row."""
    im = load(find("place-arrow")).resize((48, 48), Image.LANCZOS).crop((8, 8, 40, 40))
    a = im.split()[3]
    return [2 if a.getpixel((x, y)) > 128 else 1 if a.getpixel((x, y)) > 40 else 0
            for y in range(32) for x in range(32)]


def ui_icon_masks():
    out = []
    for name in UI_ICONS:
        if name == "#logic":
            out.extend(1 if c == "#" else 0 for row in LOGIC_ICON for c in row)
            continue
        im = Image.open(os.path.join(ROOT, "core", "assets-raw", "icons", name + ".png")).convert("RGBA")
        assert im.width <= 16 and im.height <= 16, name
        ox, oy = (16 - im.width) // 2, (16 - im.height) // 2
        mask = [0] * 256
        for y in range(im.height):
            for x in range(im.width):
                if im.getpixel((x, y))[3] >= 128:
                    mask[(oy + y) * 16 + ox + x] = 1
        out.extend(mask)
    return out


def main():
    imgs = build_images()
    imgs["logo"] = build_logo()
    pal, unique = build_palette(flatten(list(imgs.values())))
    cache = {}

    def conv(obj):
        return [v for im in flatten(obj) for v in to_indices(im, pal, cache)]

    nitems = len(ITEMS)
    units32 = [im for im, u in zip(imgs["units"], UNITS) if u[1] == 32]
    units64 = [im for im, u in zip(imgs["units"], UNITS) if u[1] == 64]
    # 128 px units: four 64x64 quarters (top left, top right, bottom left, bottom right)
    units128 = [[im.crop((qx, qy, qx + 64, qy + 64)) for qy in (0, 64) for qx in (0, 64)]
                for im, u in zip(imgs["units"], UNITS) if u[1] == 128]
    ngeneric = len(flatten(imgs["generic"]))
    arrays = [
        ("spr_floor", [len(FLOORS), FLOOR_VARIANTS, len(ORES), 256], conv(imgs["floor"])),
        ("spr_liquid_floor", [len(LIQUID_FLOORS), 256], conv(imgs["liquid_floor"])),
        ("spr_hot_floor", [len(HOT_FLOORS), FLOOR_VARIANTS, 256], conv(imgs["hot_floor"])),
        ("spr_rock", [len(ROCKS), 2, 256], conv(imgs["rock"])),
        # ores alone, over any floor (the floors without baked ores): the
        # chunks, and where their shadow darkens the floor (non-zero)
        ("spr_ore", [len(ORES) - 1, FLOOR_VARIANTS, 256], conv(ore_layers()[0])),
        ("spr_ore_shadow", [len(ORES) - 1, FLOOR_VARIANTS, 256], conv(ore_layers()[1])),
        ("spr_boulder", [len(BOULDERS), 2, 32 * 32], conv(imgs["boulder"])),
        ("spr_conveyor", [CONVEYOR_FRAMES, len(CONVEYOR_SHAPES), 4, 256], conv(imgs["conveyor"])),
        ("spr_ticonveyor", [CONVEYOR_FRAMES, len(CONVEYOR_SHAPES), 4, 256], conv(imgs["ticonveyor"])),
        ("spr_generic", [ngeneric, 256], conv(imgs["generic"])),
        ("spr_router", [256], conv(imgs["router"])),
        ("spr_junction", [256], conv(imgs["junction"])),
        ("spr_sorter", [nitems + 1, 256], conv(imgs["sorter"])),
        ("spr_press", [4, 256], conv(imgs["press"])),
        ("spr_wall_copper", [256], conv(imgs["wall_copper"])),
        ("spr_wall_copper_large", [4, 256], conv(imgs["wall_copper_large"])),
        ("spr_bridge", [5, 256], conv(imgs["bridge"])),
        ("spr_bridge_seg", [2, 256], conv(imgs["bridge_seg"])),
        ("spr_lbridge_seg", [3, 2, 256], conv(imgs["lbridge_seg"])),
        ("spr_overflow", [256], conv(imgs["overflow"])),
        ("spr_underflow", [256], conv(imgs["underflow"])),
        ("spr_power_node", [256], conv(imgs["power_node"])),
        ("spr_smelter", [2, 4, 256], conv(imgs["smelter"])),
        ("spr_generator", [2, 256], conv(imgs["generator"])),
        ("spr_drill2", [2, DRILL_FRAMES, 4, 256], conv(imgs["drill"][:2])),
        ("spr_drill3", [DRILL_FRAMES, 9, 256], conv(imgs["drill"][2])),
        ("spr_mixer", [4, 256], conv(imgs["mixer"])),
        ("spr_compressor", [2, 4, 256], conv(imgs["compressor"])),
        ("spr_weaver", [4, 256], conv(imgs["weaver"])),
        ("spr_core", [9, 256], conv(imgs["core"])),
        ("spr_items", [nitems, 64], conv(imgs["items"])),
        ("spr_turret_base1", [256], conv(imgs["turret_base"][0])),
        ("spr_turret_base2", [4, 256], conv(imgs["turret_base"][1])),
        ("spr_turret_base3", [9, 256], conv(imgs["turret_base"][2])),
        ("spr_turret_base4", [16, 256], conv(imgs["turret_base"][3])),
        ("spr_spawn", [256], conv(imgs["spawn"])),
        ("spr_stack", [256], conv(imgs["stack"])),
        ("spr_heads32", [len(HEADS32), UNIT_PX * UNIT_PX], conv(imgs["heads32"])),
        ("spr_heads64", [len(HEADS64), 64 * 64], conv(imgs["heads64"])),
        ("spr_beams", [len(BEAMS), UNIT_PX * UNIT_PX], conv(imgs["beams"])),
        ("spr_units32", [len(units32), 32 * 32], conv(units32)),
        ("spr_units64", [len(units64), 64 * 64], conv(units64)),
        ("spr_units128", [len(units128), 4, 64 * 64], conv(units128)),
        ("spr_bullets", [len(imgs["bullets"]), BULLET_PX * BULLET_PX], conv(imgs["bullets"])),
        ("spr_fx_explosion", [FX_EXPLOSION_FRAMES, 64 * 64], conv(imgs["fx_explosion"])),
        ("spr_fx_hit", [FX_HIT_FRAMES, 16 * 16], conv(imgs["fx_hit"])),
        ("spr_rubble1", [4, 256], conv(imgs["rubble"][0])),
        ("spr_rubble2", [4, 256], conv(imgs["rubble"][1])),
        ("spr_rubble3", [9, 256], conv(imgs["rubble"][2])),
        ("spr_ui_icons", [len(UI_ICONS), 256], ui_icon_masks()),
        ("spr_logo", [4, 64 * 32], conv(imgs["logo"])),
        ("spr_place_arrow", [32 * 32], place_arrow_mask()),
        ("spr_frames", [len(FRAMES), 9 * 64], conv(build_frames())),
        # item.uiIcon at the port's half scale, for the tech tree's item nodes
        ("spr_item_icons", [nitems, 256],
         conv([load(find(f"item-{i}")).resize((16, 16), Image.BOX) for i in ITEMS])),
        # liquid.uiIcon: the liquid nodes of the tree, and 8x8 for the HUD
        ("spr_liquid_icons", [len(LIQUIDS), 256],
         conv([load(find(f"liquid-{l}")).resize((16, 16), Image.BOX) for l in LIQUIDS])),
        ("spr_liquid_small", [len(LIQUIDS), 64],
         conv([load(find(f"liquid-{l}")).resize((8, 8), Image.BOX) for l in LIQUIDS])),
    ]

    h = [HEADER, "#ifndef MDSI_SPRITES_H\n#define MDSI_SPRITES_H\n\n#include <stdint.h>\n\n"]
    h.append(f"#define SPR_FLOOR_VARIANTS {FLOOR_VARIANTS}\n")
    h.append(f"#define SPR_CONVEYOR_FRAMES {CONVEYOR_FRAMES}\n")
    h.append(f"#define SPR_DRILL_FRAMES {DRILL_FRAMES}\n")
    h.append(f"#define SPR_ITEMS {nitems}\n")
    h.append(f"#define SPR_LIQUIDS {len(LIQUIDS)}\n#define SPR_LIQUID_FLOORS {len(LIQUID_FLOORS)}\n")
    h.append(f"#define SPR_HOT_FLOORS {len(HOT_FLOORS)}\n")
    h.append(f"#define SPR_CONVEYOR_SHAPES {len(CONVEYOR_SHAPES)}\n")
    h.append(f"#define SPR_UNIT_PX {UNIT_PX}\n#define SPR_BULLET_PX {BULLET_PX}\n")
    h.append(f"#define SPR_FX_EXPLOSION_FRAMES {FX_EXPLOSION_FRAMES}\n#define SPR_FX_HIT_FRAMES {FX_HIT_FRAMES}\n")
    h.append("#define SPR_PAL_CURSOR_OK 1\n#define SPR_PAL_CURSOR_BAD 2\n#define SPR_PAL_WHITE 3\n")
    h.append(f"#define SPR_PAL_MARKER {SPR_PAL_MARKER}\n#define SPR_PAL_ICON_BG 5\n#define SPR_PAL_ICON_EDGE 6\n")
    h.append(f"#define SPR_PAL_FIRST {len(RESERVED)}   /* first colour of the sprites */\n")
    h.append(f"#define SPR_PAL_TEAM {SPR_PAL_TEAM}   /* 4 team colours, sharded; their crux ones: */\n")
    h.append("#define SPR_TEAM_CRUX_COLORS { " +
             ", ".join(f"0x{bgr15(c):04x}" for c in TEAM_CRUX_COLORS) + " }\n")
    h.append("/* units, in UnitTypeId order: index in spr_units32, spr_units64 or spr_units128 */\n")
    k = {32: 0, 64: 0, 128: 0}
    for name, px, *_ in UNITS:
        h.append(f"#define SPR_UNIT_{name.upper().replace('-', '_')} {k[px]}   /* {px} px */\n")
        k[px] += 1
    h.append("#define SPR_UNIT_PX_LIST { " + ", ".join(str(u[1]) for u in UNITS) + " }\n")
    for i, name in enumerate(HEADS32):
        h.append(f"#define SPR_HEAD32_{name.upper().replace('-', '_')} {i}\n")
    for i, name in enumerate(HEADS64):
        h.append(f"#define SPR_HEAD64_{name.upper()} {i}\n")
    h.append("/* spr_generic: blocks drawn straight from their sprites; first part of\n"
             " * each block, number of variants (each size*size parts) */\n")
    first = 0
    for (name, size, _), variants in zip(GENERIC, imgs["generic"]):
        h.append(f"#define SPR_GEN_{name} {first}\n#define SPR_GEN_{name}_VARIANTS {len(variants)}\n")
        first += len(variants) * size * size
    h.append(f"#define SPR_GENERIC {first}\n")
    h.append("/* spr_ui_icons: 16x16 masks (1 = icon) */\n")
    for i, name in enumerate(UI_ICONS):
        h.append(f"#define SPR_UI_{name.strip('#').upper()} {i}\n")
    h.append("\n")
    h.append("extern const uint16_t spr_palette[256];\n")
    for name, dims, _ in arrays:
        d = "".join(f"[{x}]" for x in dims)
        h.append(f"extern const uint8_t {name}{d};\n")
    h.append("\n#endif\n")

    c = [HEADER, '#include "sprites.h"\n\n']
    pal16 = [bgr15(p) for p in pal] + [0] * (256 - len(pal))
    c.append("const uint16_t spr_palette[256] = {\n")
    for i in range(0, 256, 16):
        c.append("    " + ",".join(f"0x{v:04x}" for v in pal16[i:i + 16]) + ",\n")
    c.append("};\n\n")
    for name, dims, data in arrays:
        expected = 1
        for x in dims:
            expected *= x
        assert len(data) == expected, (name, len(data), expected)
        c.append(c_array(name, dims, data))

    with open(os.path.join(OUT_DIR, "sprites.h"), "w") as f:
        f.write("".join(h))
    with open(os.path.join(OUT_DIR, "sprites.c"), "w") as f:
        f.write("".join(c))
    total = sum(len(d) for _, _, d in arrays)
    print(f"{unique} colores distintos -> paleta de {len(pal)}; {total} bytes de pixeles")


if __name__ == "__main__":
    main()
