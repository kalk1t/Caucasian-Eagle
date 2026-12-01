# Nyxara's animations: LTX 2.3 reference videos

Made 2026-12-01 from the game as it is now (0.5.6 in progress). Each video is a reference for two uses:

- the RGB mocap, which takes her body's motion from it;
- Claude, who pulls its frames out and reworks her clips in Blender to its poses and timing, and fixes what the mocap gets wrong.

**Only what the game plays: 48 references.** Left out, because the game no longer uses them (most live on in the Character Lab):
- C, the feather storm, and V, the thrown swords: out of the game since 2026-11-21;
- F in flight: out since 2026-11-26 (F is on foot only);
- six of the twenty combo moves: TALON FLICK, TWIN FANG, NEEDLE, UPDRAFT, EAGLE DIVE and GROUND WAVE (none of the game's combos uses them);
- the six finishing kills not kept (TALON CROSS, EAGLE'S PLUNGE, GALE SLIDE, HEARTPIERCE, MOONLIT FLASH, RISING TALON);
- her old flight clips (the game poses her flight in code, the EAGLE way);
- the stair clip (off: she takes stairs with her run);
- the Mixamo clips her moves are cut from.

**E (COCOON)** has no body motion of its own: she holds her guard (10) while her wings close round her.

**Her wings are not in any video.** They are her own model (`art/nyxara/Wings.glb`, three bones a wing on her rig), and their motion is added in Blender after the body is done, as it is now.

## Settings for every video

| Setting | Value |
|---|---|
| Model | LTX 2.3, text to video |
| Steps | the full model: 40 to 50 (60 only if a test shows it's better); a distilled model: its own few (about 8) |
| Extra LoRA | none (Ingredients off) |
| Frame rate | 24 fps |
| Frames | 24 × seconds + 1, always a valid count (8n + 1): 5 s = 121, 6 s = 145, 8 s = 193, 10 s = 241, 12 s = 289 |
| Size | 16:9 · 1280 × 704 for all 48 (your largest: width 1280, height 704) |
| Upscale | your 2x spatial upscaler on each: 1280 × 704 becomes 2560 × 1408 |
| If a long one runs out of memory | 1024 × 576 (2048 × 1152 upscaled), or make it shorter |
| Takes | 3 of each, with seeds 1, 2 and 3; keep the best and write its seed in the file name |
| Negative prompt | A for a still camera, B where the camera travels beside her (below) |
| Camera option | if your workflow has a camera-motion setting, leave it off: each prompt says what the camera does |

Why these numbers:
- **Sizes and frame counts.** LTX 2.3 needs width and height divisible by 32, and a frame count of 8n + 1: 1280 × 704 and 1024 × 576 are, and the upscale's doubling keeps them so.
- **Size and aspect.** Every video is landscape at 1280 × 704, your largest. With the height at most 704 in any shape of picture, an upright one would give a standing body no more pixels (about 630 px tall, 1,260 after the upscale), so landscape it is: it leaves room for her swords and her steps.
- **The upscale.** Your 2x spatial upscaler doubles each video after its first pass, to 2560 × 1408: sharper hands, feet and edges help the mocap find her joints. To save time, compare a video's 3 seeds with the upscale switched off, then make the one you keep again with it on (the same seed and settings, the seed fixed): its motion should stay the same, only sharper; check that it does.
- **Seeds.** The seed is the random number a video starts from. Each number gives a different take of the same prompt, and the same number with the same settings gives the same video again; no number is better than another. Set the seed's "control after generate" to fixed and type 1, then 2, then 3, so the number you see is the one that made the video.
- **Steps.** The full LTX 2.3 model is usually run at 30 to 50 steps. 60 is allowed, but takes 1.5 times as long as 40, and there are 144 takes. Try one video at 40 and at 60 with the same seed: keep 60 only if her hands and feet look better in the fastest moment. A distilled model, or the full one with the distilled LoRA, is made for few steps (about 8): leave those as they are.
- **Extra LoRA: none.** Ingredients (ic-lora-ingredients-0.9) keeps one character, props and place the same across clips, from a reference sheet: one picture of them laid out on black that you would make first. It isn't meant for text to video without one, and it was trained smaller (768 × 448). These videos need only her motion: the mocap reads it and it goes onto Nyxara, and every prompt already describes the same performer in the same words.
- **Length.** 5 to 12 s each, well under your 15 s: a short video keeps her body steadier, and each one has a second before and after its move.
- **Total.** 332 s for all 48, 344 s with the two optional ones (07b and 08b): under 6 minutes, and about 17 minutes with 3 seeds each.

**Negative prompt A** (still camera):
```text
slow motion, time-lapse, sped up, camera movement, camera shake, panning, zooming, cuts, scene change, two people, crowd, mirror, reflection, cropped body, feet out of frame, head out of frame, close-up, heavy motion blur, morphing, warped body, extra limbs, missing limbs, merged limbs, twisted joints, deformed hands, extra fingers, flickering, wings, armour, cape, skirt, dress, loose hair, glowing effects, sparks, magic, smoke, text, subtitles, watermark, logo, music video, dancing, blurry, low quality, still image
```
**Negative prompt B** (the camera travels beside her: the runs and the riding):
```text
slow motion, time-lapse, sped up, camera shake, sudden camera jumps, zooming, cuts, scene change, two people, crowd, mirror, reflection, cropped body, feet out of frame, head out of frame, close-up, heavy motion blur, morphing, warped body, extra limbs, missing limbs, merged limbs, twisted joints, deformed hands, extra fingers, flickering, wings, armour, cape, skirt, dress, loose hair, glowing effects, sparks, magic, smoke, text, subtitles, watermark, logo, music video, dancing, blurry, low quality, still image
```
Paste A or B into the workflow's own negative prompt field, never into the prompt: there its words (slow motion, camera movement, two people) would ask for those very things. A negative prompt only acts on the full model with CFG above 1. The distilled model runs at CFG 1 and ignores it; the prompts are written to work without it.

**Audio prompts.** Each one asks for sound effects only: no music (music makes these models dance) and no voice (a voice makes them move her mouth). LTX's model card says audio without speech can come out weaker; that doesn't matter here.

## The same woman in every video

Every prompt describes the same performer, studio and swords word for word, so all the takes match:

- **A plain human.** No wings, armour, dress or effects: they confuse a body tracker.
- **Fitted black clothes on a light-grey studio**, so her limbs stand out. Her hair is in a bun, so her neck and shoulders show.
- **Red bands on her right wrist and right ankle.** If a band jumps to the other side, the video swapped her limbs there (most likely in a turn); don't use that part.
- **Swords.** Plain dull steel, blades about 80 cm. One in each hand when she fights; crossed on her back when she explores or flies.

Optional: for one body across every video, make one still of her in the studio and start each video from it (LTX image to video). That takes four stills: at ease, in her guard, in the flying harness and on the horse.

## Checking a take before it goes to the mocap (and to me)

- Her whole body is in frame on every frame: head, both hands, both feet.
- She is as big in the picture as the move allows: at 1280 × 704 the mocap needs every pixel. In a move done on the spot she should stand at least a third of the picture's height; if the model framed her small, try another seed.
- The camera is still. On the travelling shots it moves smoothly, without jumps.
- **Real speed.** A sword cut whips through in a quarter to half a second. If it floats, it's slow motion: throw it away.
- Her hands keep their swords. No melting fingers, no legs passing through each other, and planted feet don't slide.
- **Turns** (21, 22, 25): step through the turn frame by frame and watch the red bands. If every take swaps her limbs, make the move without the turn (the same arms, facing the front) and I add the turn in Blender. The game already adds turning by code to CYCLONE.

Save them as `videos/<number>_<name>_s<seed>.mp4` in this folder, for example `videos/11_flash_step_s1234.mp4`. The `videos/` folder stays out of git: the repository is public and the files are big.

## What I do with a video you choose

1. Pull its frames out (24 a second) into sheets, mark the key poses (the wind-up, the strike, the follow-through, the recovery) and count their timing in frames.
2. With your mocap file: put it on her skeleton in Blender, then clean it up:
   - plant her feet and put her hands on the sword grips;
   - close the loops and join each clip to the moves before and after it;
   - fit it to her proportions, add her wings, and set the game's pace.
3. Where there is no mocap or it fails (turns, flight, riding): pose her rig to the video's key poses at the video's timing.
4. Film her in the Character Lab and put the film beside the video to compare.

## The list

| # | Animation | In the game | Aspect | Width × height | Length | Frames | Camera |
|---|---|---|---|---|---|---|---|
| 01 | Stand, at ease | nothing near; loop | 16:9 | 1280 × 704 | 10 s | 241 | still |
| 02 | Ctrl pace | Ctrl; loop | 16:9 | 1280 × 704 | 8 s | 193 | travelling |
| 03 | Run | W; loop | 16:9 | 1280 × 704 | 8 s | 193 | travelling |
| 04 | Sprint | Shift; loop | 16:9 | 1280 × 704 | 8 s | 193 | travelling |
| 05 | Backwards | S; loop | 16:9 | 1280 × 704 | 6 s | 145 | travelling |
| 06 | Run with swords drawn | near creatures; loop | 16:9 | 1280 × 704 | 8 s | 193 | travelling |
| 07 | Jump (07b: swords drawn) | Space | 16:9 | 1280 × 704 | 6 s | 145 | still, side |
| 08 | Fall (08b: swords drawn) | dropping; loop | 16:9 | 1280 × 704 | 6 s | 145 | still |
| 09 | Drawing and sheathing | a fight begins, ends | 16:9 | 1280 × 704 | 8 s | 193 | still |
| 10 | Guard (and E) | fighting; loop | 16:9 | 1280 × 704 | 12 s | 289 | still |
| 11 | FLASH STEP | LMB | 16:9 | 1280 × 704 | 6 s | 145 | still, side |
| 12 | DRAW CUT | LMB | 16:9 | 1280 × 704 | 5 s | 121 | still |
| 13 | SWALLOW DART | LMB | 16:9 | 1280 × 704 | 6 s | 145 | still, side |
| 14 | LOW FANG | LMB | 16:9 | 1280 × 704 | 5 s | 121 | still |
| 15 | FLECHE | LMB | 16:9 | 1280 × 704 | 6 s | 145 | still, side |
| 16 | HIT AND FADE | LMB | 16:9 | 1280 × 704 | 5 s | 121 | still |
| 17 | HEAVY CLEAVE | RMB | 16:9 | 1280 × 704 | 5 s | 121 | still |
| 18 | CRESCENT | RMB, changing hands | 16:9 | 1280 × 704 | 5 s | 121 | still |
| 19 | MOUNTAIN BREAKER | RMB | 16:9 | 1280 × 704 | 6 s | 145 | still |
| 20 | MOONFALL | RMB | 16:9 | 1280 × 704 | 5 s | 121 | still |
| 21 | PINWHEEL | changing hands | 16:9 | 1280 × 704 | 5 s | 121 | still |
| 22 | CYCLONE | changing hands | 16:9 | 1280 × 704 | 6 s | 145 | still |
| 23 | TWIN SLASH | changing hands | 16:9 | 1280 × 704 | 5 s | 121 | still |
| 24 | GALE RUSH | changing hands | 16:9 | 1280 × 704 | 6 s | 145 | still, side |
| 25 | REAPER'S WHEEL | finishing kill | 16:9 | 1280 × 704 | 8 s | 193 | still |
| 26 | MOUNTAIN BREAKER, the kill | finishing kill | 16:9 | 1280 × 704 | 8 s | 193 | still |
| 27 | TEMPEST FLURRY | finishing kill | 16:9 | 1280 × 704 | 8 s | 193 | still |
| 28 | HEADSMAN | finishing kill | 16:9 | 1280 × 704 | 8 s | 193 | still |
| 29 | The slide dash | F | 16:9 | 1280 × 704 | 6 s | 145 | still, side |
| 30 | THREAD STEP, out | Q | 16:9 | 1280 × 704 | 6 s | 145 | still, side |
| 31 | THREAD STEP, the way back | Q again | 16:9 | 1280 × 704 | 6 s | 145 | still, side |
| 32 | Struck | a blow lands | 16:9 | 1280 × 704 | 6 s | 145 | still |
| 33 | Death | her health gone | 16:9 | 1280 × 704 | 8 s | 193 | still |
| 34 | Take-off | Space held | 16:9 | 1280 × 704 | 6 s | 145 | still |
| 35 | Hovering | in the air, still | 16:9 | 1280 × 704 | 8 s | 193 | still |
| 36 | Flying | flying on | 16:9 | 1280 × 704 | 8 s | 193 | still, side |
| 37 | Flying fast | Shift in flight | 16:9 | 1280 × 704 | 6 s | 145 | still, side |
| 38 | Climbing | flying up | 16:9 | 1280 × 704 | 6 s | 145 | still, side |
| 39 | Diving | flying down | 16:9 | 1280 × 704 | 6 s | 145 | still, side |
| 40 | Landing | a flight's end | 16:9 | 1280 × 704 | 6 s | 145 | still |
| 41 | Getting on a horse | G | 16:9 | 1280 × 704 | 8 s | 193 | still |
| 42 | On a standing horse, backing | S | 16:9 | 1280 × 704 | 10 s | 241 | still |
| 43 | Riding at a walk | Ctrl | 16:9 | 1280 × 704 | 8 s | 193 | travelling |
| 44 | Riding at a canter | W | 16:9 | 1280 × 704 | 8 s | 193 | travelling |
| 45 | Riding at a gallop | Shift | 16:9 | 1280 × 704 | 8 s | 193 | travelling |
| 46 | A leap on horseback | Space | 16:9 | 1280 × 704 | 8 s | 193 | travelling |
| 47 | Stopping the horse | S | 16:9 | 1280 × 704 | 8 s | 193 | travelling |
| 48 | Getting down | G | 16:9 | 1280 × 704 | 8 s | 193 | still |

---

## On foot, swords on her back

### 01 · Stand, at ease (loop)
- **In the game:** `Stand`, an 8 s loop, when nothing is near.
- **Video:** 16:9 · 1280 × 704 · 10 s · 241 frames · still camera · negative A.
- **Keep:** 8 s with her feet still; the game loops it.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. Two sheathed swords are strapped crossed on her back, their handles standing up over her shoulders. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, and does not move, pan, tilt or zoom; her whole body, from head to feet, stays in frame the whole time. She stands at ease, feet a little apart, arms relaxed at her sides, breathing calmly. She slowly shifts her weight from one leg to the other, rolls her right shoulder once, turns her head to look left and then right, and settles back to the centre. Her feet stay planted the whole time. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: quiet room tone, slow calm breathing, a soft rustle of cloth as she shifts her weight, the faint creak of leather straps.
```

### 02 · Ctrl pace (loop)
- **In the game:** Ctrl, about 5 m/s: her walk, three times as fast, in the SHADOW DASH way you chose (crouched, bowed far forward, arms swept straight back). A real walk can't look right at that speed, so the reference is a low, quick jog in the same shape.
- **Video:** 16:9 · 1280 × 704 · 8 s · 193 frames · the camera travels beside her · negative B.
- **Keep:** one clean cycle (two steps). The game loops it and takes her travel out.

```text
A tracking shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, jogging along the long, flat floor of an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit. Two sheathed swords are strapped crossed on her back, their handles standing up over her shoulders. The camera travels smoothly beside her at her speed, at chest height, on her right side and a little in front of her, keeping her whole body centred and the same size in frame. She jogs low and light in a crouched stance: knees well bent, body bowed far forward from the hips, head up looking ahead, both arms swept straight back behind her and held there. Her steps are quick and short and land on the balls of her feet; her head stays level, without bouncing. She is already jogging in the first frame and keeps the same even pace to the end. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: quick light footsteps on a hard floor in an even rhythm, steady breathing, the soft swish of her clothes.
```

### 03 · Run, W (loop)
- **In the game:** W, 9.6 m/s: her run clip in the SHADOW DASH way.
- **Video:** 16:9 · 1280 × 704 · 8 s · 193 frames · travelling camera · negative B.
- **Keep:** one clean cycle.

```text
A tracking shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, running along the long, flat floor of an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit. Two sheathed swords are strapped crossed on her back, their handles standing up over her shoulders. The camera travels smoothly beside her at her speed, at chest height, on her right side and a little in front of her, keeping her whole body centred and the same size in frame. She runs fast in a low, crouched stance like a ninja run: knees bent, body bowed far forward from the hips, head up looking ahead, both arms swept straight back behind her and held there. Her strides are long and quick and land on the balls of her feet; her head stays level. She is already running at full pace in the first frame and keeps it to the end. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: fast, even footsteps on a hard floor, quick breathing, air rushing past, her clothes flapping.
```

### 04 · Sprint, Shift (loop)
- **In the game:** Shift, 16.2 m/s: faster than any person runs, so the game plays the clip faster. The reference gives it real steps.
- **Video:** 16:9 · 1280 × 704 · 8 s · 193 frames · travelling camera · negative B.
- **Keep:** one clean cycle.

```text
A tracking shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, sprinting along the long, flat floor of an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit. Two sheathed swords are strapped crossed on her back, their handles standing up over her shoulders. The camera travels smoothly beside her at her speed, at chest height, on her right side and a little in front of her, keeping her whole body centred and the same size in frame. She sprints flat out, as fast as a person can run, in a very low crouch: her chest bowed far forward over her knees, head up looking ahead, both arms swept straight back behind her and held still, long driving strides landing on the balls of her feet, her head level. She is already sprinting at full speed in the first frame and keeps it to the end. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: very fast, hard footsteps in a driving rhythm, sharp breathing, strong wind rushing past, her clothes snapping.
```

### 05 · Backwards, S (loop)
- **In the game:** S, 3.75 m/s: today her walk played backwards.
- **Video:** 16:9 · 1280 × 704 · 6 s · 145 frames · travelling camera · negative B.
- **Keep:** one clean cycle.

```text
A tracking shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, moving backwards along the long, flat floor of an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit. Two sheathed swords are strapped crossed on her back, their handles standing up over her shoulders. The camera travels smoothly beside her at her speed, at chest height, on her right side and a little in front of her, keeping her whole body centred and the same size in frame. Facing forward the whole time, she hurries backwards in a low crouch with short, quick, light steps that land on the balls of her feet, her arms a little out from her sides for balance, her eyes ahead. She is already moving backwards in the first frame and keeps an even pace to the end. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: quick, light, scuffing footsteps on a hard floor, steady breathing.
```

### 06 · Run with swords drawn (loop)
- **In the game:** whenever she is armed: a creature within 14 m, a fight, or 5 s after one. Today it is the run's legs with the guard's arms. One reference serves Ctrl, W and Shift, played at their speeds.
- **Video:** 16:9 · 1280 × 704 · 8 s · 193 frames · travelling camera · negative B.
- **Keep:** one clean cycle.

```text
A tracking shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, running along the long, flat floor of an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera travels smoothly beside her at her speed, at chest height, on her right side and a little in front of her, keeping her whole body centred and the same size in frame. She runs fast in a low crouch, her body bowed forward from the hips, her head up looking ahead, holding both swords ready before her hips with the blades angled up and forward; her arms stay steady while her legs drive. She is already running in the first frame and keeps an even pace to the end. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: fast footsteps on a hard floor, quick breathing, the faint ring of steel moving through the air.
```

### 07 · Jump, Space
- **In the game:** `Jump`, 0.9 s. The game carries her through the air; the clip gives her body's motion.
- **Video:** 16:9 · 1280 × 704 · 6 s · 145 frames · still camera from her side · negative A.
- **Keep:** from the push-off to the landing.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. Two sheathed swords are strapped crossed on her back, their handles standing up over her shoulders. The camera is fixed on a tripod at chest height, far back on her right side and a little in front of her, and does not move, pan, tilt or zoom; she moves across the frame from left to right, and her whole body stays in frame the whole time. From the first frame she runs in from the left with two quick strides, springs off her left foot and leaps forward and high, both knees drawing up under her and both arms swinging up for lift, lands on both feet with bent knees about two and a half metres on, and takes one more stride before stopping. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: quick footsteps, a sharp push-off, a short breath out, a soft double thud as both feet land, two more footsteps.
```
**07b, with swords drawn (optional; the game's armed jump):** use the same prompt with two changes. Replace the sentence about the swords on her back with *"She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand."* Replace *"both arms swinging up for lift"* with *"holding both swords ready before her"*.

### 08 · Fall (loop)
- **In the game:** `Fall`, a 1 s loop, while she drops off a brink or a jump carries on falling.
- **Video:** 16:9 · 1280 × 704 · 6 s · 145 frames · still camera · negative A.
- **Keep:** the second in the air.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, standing on the edge of a high platform at the top of the frame, above a deep pit of soft grey foam blocks at the bottom of the frame, in an empty motion-capture studio with a seamless light-grey backdrop, evenly lit. Two sheathed swords are strapped crossed on her back, their handles standing up over her shoulders. The camera is fixed on a tripod far back, level with the middle of the drop, three-quarters in front of her from her right, and does not move, pan, tilt or zoom; her whole body stays in frame for the whole fall. Within the first second she steps off the edge and drops about three metres, feet first, into the foam: in the air her arms rise up and out to her sides for balance, her legs bend a little and stay apart, her body stays upright and her head looks down to where she will land. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a step on a hard edge, rushing air, a deep soft thump into foam, foam blocks shifting.
```
**08b, with swords drawn (optional; the game's armed fall):** replace the sentence about the swords on her back with *"She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand."* Replace *"her arms rise up and out to her sides"* with *"her arms rise up and out to her sides, a sword in each hand"*.

### 09 · Drawing and sheathing the swords
- **In the game:** `Sword_Reach`, a single pose (her hands on the handles over her shoulders). Her arms pass through it whenever her swords go from her back to her hands, or back.
- **Video:** 16:9 · 1280 × 704 · 8 s · 193 frames · still camera · negative A.
- **Keep:** both halves, the draw and the sheathe.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. Two sheathed swords are strapped crossed on her back, their handles standing up over her shoulders. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, and does not move, pan, tilt or zoom; her whole body, from head to feet, stays in frame the whole time. She stands at ease. Within the first second she reaches both hands up over her shoulders, grips both handles and draws both swords from their sheaths in one smooth sweep up and forward, bringing them down into her fighting guard: feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out. She holds the guard for a second. Then she raises both swords back over her shoulders, slides them down into their sheaths, lets her arms fall to her sides and stands at ease to the end. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: two blades scraping out of leather sheaths, a soft whoosh, her feet settling, a pause, two blades sliding back into the sheaths with a click, the rustle of cloth.
```

---

## Fighting, swords in hand

### 10 · Guard (loop), and E
- **In the game:** `Idle`, a 10 s loop, whenever she is on guard: in a fight, with a creature within 14 m, and for 5 s after. It is also her body while E (COCOON) closes her wings round her.
- **Video:** 16:9 · 1280 × 704 · 12 s · 289 frames · still camera · negative A.
- **Keep:** 10 s with her feet still; the game loops it.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, and does not move, pan, tilt or zoom; her whole body and both swords stay in frame the whole time. She stands in her fighting guard: feet apart with her left foot forward, knees bent, weight low and balanced, both hands low at her hips, both blades angled up and out. She breathes steadily, shifts her weight a little from foot to foot, eases her shoulders, turns her blades slightly, and watches straight ahead, always ready. Her feet stay planted the whole time. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: quiet room tone, steady controlled breathing, the faint creak of leather grips, a soft metallic shimmer as a blade turns.
```

### The fourteen combo moves (11 to 24)

The game plays one combo for each of her gears:

| Gear | Combo |
|---|---|
| Before her first gear, and THE HIGHLANDS | STONE WHEEL |
| AMIRANI'S FIRE | FORGE DANCE |
| MOONLIT | GLACIER WHEEL |

Each combo has three strings: one for LMB, one for RMB, and one for changing hands (the other button clicked on without a pause). Under each move below, "In the game" says where it falls.

All fourteen go:
- 16:9 · 1280 × 704 · negative A;
- 5 s (121 frames) for a move in place, with the camera three-quarters in front of her;
- 6 s (145 frames) for a move that travels, with the camera at her side.

From each, keep her guard, the move, and her guard again.

In the game each combo plays its moves at its own pace, and the game moves her forward and back by code. Make the reference at real speed and let her really step; I set the game's timing and distances afterwards.

### 11 · FLASH STEP
- **In the game:** LMB's first move (before her first gear, THE HIGHLANDS and AMIRANI'S FIRE); LMB's third (MOONLIT). This is the version the game has played since 0.5.3:
  - the right sword raised high behind her;
  - a lunge of about 3 m, and the cut as she arrives;
  - a low crouch with both swords out wide, then up into her guard.
- **Video:** 16:9 · 1280 × 704 · 6 s · 145 frames · still camera from her side · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, far back on her right side and a little in front of her, and does not move, pan, tilt or zoom; she moves across the frame from left to right, and her whole body stays in frame the whole time. She starts in her fighting guard at the left of the frame, facing right, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she draws her right sword back high behind her head, then bursts forward in one explosive lunging dash of about three metres and slashes the right sword down and across as she arrives; she lands from the dash in a deep, low crouch with both swords flung out wide to her sides, holds the crouch for a moment, and rises into her guard. She holds her guard, still, to the end of the shot. The dash and the cut are fast and sharp. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a sharp scuff of a push-off, a fast rush of air, a sharp blade whoosh, both feet landing hard in a crouch, a breath out, quiet room tone.
```

### 12 · DRAW CUT
- **In the game:** LMB's second move (before her first gear, and THE HIGHLANDS). Her left sword.
- **Video:** 16:9 · 1280 × 704 · 5 s · 121 frames · still camera · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, far enough back that both swords stay in frame, and does not move, pan, tilt or zoom; her whole body, from head to feet, stays in frame the whole time. She starts in her fighting guard, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she lifts her left sword high over her left shoulder, steps forward with her left foot and cuts down and then level across in front of her at waist height, from her left to her right, the blade ending far out on her right, while her right sword stays up in guard. Then she returns to her guard and holds it, still, to the end of the shot. The cut is fast and sharp. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: one quick step, a long sweeping blade whoosh, a short breath out, quiet room tone.
```

### 13 · SWALLOW DART
- **In the game:** LMB's third move (before her first gear, THE HIGHLANDS and AMIRANI'S FIRE). Her right sword: in about 2.6 m and back out about 1.2 m.
- **Video:** 16:9 · 1280 × 704 · 6 s · 145 frames · still camera from her side · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, far back on her right side and a little in front of her, and does not move, pan, tilt or zoom; she moves across the frame from left to right, and her whole body stays in frame the whole time. She starts in her fighting guard at the left of the frame, facing right, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she darts forward low for about two and a half metres, cuts her right sword up from low to high as she arrives, and at once hops back about a metre on both feet, landing light in her guard. She holds her guard, still, to the end of the shot. The dart and the cut are fast and sharp. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: two quick light steps, a rising blade whoosh, a light hop and landing, a breath out.
```

### 14 · LOW FANG
- **In the game:** LMB's second move (AMIRANI'S FIRE). Her left sword, at the legs.
- **Video:** 16:9 · 1280 × 704 · 5 s · 121 frames · still camera · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, far enough back that both swords stay in frame, and does not move, pan, tilt or zoom; her whole body, from head to feet, stays in frame the whole time. She starts in her fighting guard, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she drops into a deep forward lunge and cuts her left sword down and across at shin height in front of her, from her left to her right, her right sword held up high in guard. Then she returns to her guard and holds it, still, to the end of the shot. The cut is fast and sharp. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a heavy forward step, a low blade whoosh close to the floor, a breath out.
```

### 15 · FLECHE
- **In the game:** LMB's first move (MOONLIT). A run of about 3 m in, then her left sword driven through.
- **Video:** 16:9 · 1280 × 704 · 6 s · 145 frames · still camera from her side · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, far back on her right side and a little in front of her, and does not move, pan, tilt or zoom; she moves across the frame from left to right, and her whole body stays in frame the whole time. She starts in her fighting guard at the left of the frame, facing right, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she runs forward low and fast for about three metres and, on the last stride, drives her left sword straight forward at waist height with her whole body behind it, arm and blade in one line as if running it through a target, then stops and draws the sword back into her guard. She holds her guard, still, to the end of the shot. The thrust is fast and hard. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: three quick running steps, a hard stamp on the last, a sharp straight blade whoosh, a breath out.
```

### 16 · HIT AND FADE
- **In the game:** LMB's second move (MOONLIT). Her left sword, then a hop back of about 1.2 m.
- **Video:** 16:9 · 1280 × 704 · 5 s · 121 frames · still camera · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, far enough back that both swords stay in frame, and does not move, pan, tilt or zoom; her whole body, from head to feet, stays in frame the whole time. She starts in her fighting guard, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she cuts her left sword down diagonally from high on her left to low on her right, and straight away hops back about a metre and a half on both feet, landing light in her guard. She holds her guard, still, to the end of the shot. The cut is fast and sharp. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a blade whoosh, a quick double scuff as she hops back, a soft landing.
```

### 17 · HEAVY CLEAVE
- **In the game:** RMB's first move (before her first gear, THE HIGHLANDS and AMIRANI'S FIRE); RMB's second (MOONLIT). Her right sword, down from high with all her weight.
- **Video:** 16:9 · 1280 × 704 · 5 s · 121 frames · still camera · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, far enough back that both swords stay in frame, and does not move, pan, tilt or zoom; her whole body, from head to feet, stays in frame the whole time. She starts in her fighting guard, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she steps forward, raises her right sword high above her head with her left arm drawn back for balance, and brings it down hard in front of her with all her weight behind it, dropping into a deep lunge as the blade comes down to waist height. Then she returns to her guard and holds it, still, to the end of the shot. The blow is fast and heavy. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a heavy step, a deep heavy blade whoosh, a strong breath out.
```

### 18 · CRESCENT
- **In the game:**
  - RMB's second move (before her first gear, and THE HIGHLANDS) and RMB's first (MOONLIT);
  - also changing hands, second move (before her first gear, and THE HIGHLANDS) and first (MOONLIT).

  Her left sword, a wide level sweep.
- **Video:** 16:9 · 1280 × 704 · 5 s · 121 frames · still camera · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, far enough back that both swords stay in frame, and does not move, pan, tilt or zoom; her whole body, from head to feet, stays in frame the whole time. She starts in her fighting guard, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she steps forward and sweeps her left sword in a wide, level arc at chest height, from far out on her left round in front of her to far out on her right, her hips and shoulders turning with the sweep, her right sword held up in guard. Then she returns to her guard and holds it, still, to the end of the shot. The sweep is fast and sharp. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a step, a long level blade whoosh, a breath out.
```

### 19 · MOUNTAIN BREAKER
- **In the game:** RMB's third move (before her first gear, THE HIGHLANDS and AMIRANI'S FIRE). The right sword across, a hop, and both blades down into the ground.
- **Video:** 16:9 · 1280 × 704 · 6 s · 145 frames · still camera · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, far enough back that both swords stay in frame, and does not move, pan, tilt or zoom; her whole body, from head to feet, stays in frame the whole time. She starts in her fighting guard, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she slashes her right sword across in front of her from right to left at chest height, then hops forward off both feet, raises both swords high above her head and drives both blades point-down into the floor in front of her as she lands in a deep crouch; she holds them there for a moment, pulls them out and rises into her guard. She holds her guard, still, to the end of the shot. The blows are fast and heavy. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a blade whoosh, a hop, two blades striking a hard floor with a deep thud and a ring of steel, a breath out.
```

### 20 · MOONFALL
- **In the game:** RMB's second move (AMIRANI'S FIRE); RMB's third (MOONLIT). The right sword down from high, on down to the ground.
- **Video:** 16:9 · 1280 × 704 · 5 s · 121 frames · still camera · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, far enough back that both swords stay in frame, and does not move, pan, tilt or zoom; her whole body, from head to feet, stays in frame the whole time. She starts in her fighting guard, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she steps in with her left foot, raises her right sword high above her head and brings it straight down in front of her with all her weight, bending her knees and following through until the blade's point touches the floor in front of her feet. Then she returns to her guard and holds it, still, to the end of the shot. The blow is fast and heavy. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a step, a deep falling blade whoosh, a light clink of the point on the floor, a breath out.
```

### 21 · PINWHEEL (a turn)
- **In the game:** changing hands, first move (before her first gear, and THE HIGHLANDS) and second (AMIRANI'S FIRE). One whole turn with both blades out.
- **Video:** 16:9 · 1280 × 704 · 5 s · 121 frames · still camera · negative A.
- **Check the turn** frame by frame: see "Checking a take" above.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, far enough back that both swords stay in frame, and does not move, pan, tilt or zoom; her whole body, from head to feet, stays in frame the whole time. She starts in her fighting guard, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she steps forward and spins once fully round on the spot, both swords held straight out to her sides at shoulder height like the arms of a pinwheel, cutting all around her, and stops facing the same way as she started. Then she returns to her guard and holds it, still, to the end of the shot. The turn is fast and controlled. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a pivoting scuff of shoes, a whirling double blade whoosh all round, a breath out.
```

### 22 · CYCLONE (turns)
- **In the game:** changing hands, third move (before her first gear, THE HIGHLANDS and MOONLIT) and fourth (AMIRANI'S FIRE). Turn after turn, both blades out. The game adds turning by code, so a clean turn matters more than how many.
- **Video:** 16:9 · 1280 × 704 · 6 s · 145 frames · still camera · negative A.
- **Check the turns** frame by frame.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, far enough back that both swords stay in frame, and does not move, pan, tilt or zoom; her whole body, from head to feet, stays in frame the whole time. She starts in her fighting guard, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she steps forward and whirls round on the spot twice, fast, both swords held straight out to her sides at shoulder height, and stops facing the same way as she started. Then she returns to her guard and holds it, still, to the end of the shot. The turns are fast and controlled. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: quick pivoting scuffs, a whirling blade whoosh round and round, a breath out.
```

### 23 · TWIN SLASH
- **In the game:** changing hands, first move (AMIRANI'S FIRE) and second (MOONLIT). Her left sword: down from high, and straight back across.
- **Video:** 16:9 · 1280 × 704 · 5 s · 121 frames · still camera · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, far enough back that both swords stay in frame, and does not move, pan, tilt or zoom; her whole body, from head to feet, stays in frame the whole time. She starts in her fighting guard, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she steps forward and cuts her left sword down diagonally from high on her left to low on her right, then at once slashes it straight back across in front of her chest from right to left. Then she returns to her guard and holds it, still, to the end of the shot. The cuts are fast and sharp. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a step, two quick blade whooshes, a breath out.
```

### 24 · GALE RUSH
- **In the game:** changing hands, third move (AMIRANI'S FIRE). Running in about 2.4 m with two cuts of her left sword, low then across.
- **Video:** 16:9 · 1280 × 704 · 6 s · 145 frames · still camera from her side · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, far back on her right side and a little in front of her, and does not move, pan, tilt or zoom; she moves across the frame from left to right, and her whole body stays in frame the whole time. She starts in her fighting guard at the left of the frame, facing right, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she runs forward low for about two and a half metres and, as she arrives, cuts her left sword low across at knee height and on at once into a second cut across at chest height, then stops and settles into her guard. She holds her guard, still, to the end of the shot. The cuts are fast and sharp. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: quick running steps, two blade whooshes, low then high, a breath out.
```

### The four finishing kills (25 to 28)

One kill in two is finished, with one of these four at random, never the same twice running. In the game she goes in to the creature, and the game lifts her to a tall one's height. In the videos she strikes at an imaginary opponent: no dummy or second person, who would confuse the tracker or hide her body.

All four: 16:9 · 1280 × 704 · 8 s · 193 frames · still camera · negative A.

### 25 · REAPER'S WHEEL (a turn)
- **In the game:** `Finish_Wheel`, 2.3 s. One whole turn with both blades out, then the right sword brought down from high.
- **Check the turn** frame by frame.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, far enough back that both swords stay in frame, and does not move, pan, tilt or zoom; her whole body, from head to feet, stays in frame the whole time. She starts in her fighting guard, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she takes two quick steps in toward an imaginary opponent, spins once fully round on the spot with both swords held straight out to her sides at shoulder height, and coming out of the turn raises her right sword high above her head and brings it straight down in front of her with all her weight, ending low with the blade at knee height. She holds that pose for a moment, then rises into her guard and holds it, still, to the end of the shot. The turn and the blow are fast and powerful. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: two quick steps, a whirling blade whoosh all round, a heavy downward whoosh, a strong breath out, then quiet room tone.
```

### 26 · MOUNTAIN BREAKER, the kill
- **In the game:** `Finish_Breaker`, 2.3 s. The right sword across, a hop of about half a metre, and both blades down into the ground before it.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, far enough back that both swords stay in frame, and does not move, pan, tilt or zoom; her whole body, from head to feet, stays in frame the whole time. She starts in her fighting guard, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she steps in toward an imaginary opponent and slashes her right sword across at chest height from right to left, then leaps up and forward off both feet, raising both swords high above her head, and comes down driving both blades point-first into the floor in front of her, landing in a deep crouch. She stays down for a moment, then pulls the swords out, rises into her guard and holds it, still, to the end of the shot. The blows are fast and heavy. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a step, a blade whoosh, a push-off, a rush of air, two blades striking a hard floor with a deep thud and a ring of steel, a strong breath out.
```

### 27 · TEMPEST FLURRY
- **In the game:** `Finish_Flurry`, 2.4 s. Four cuts of her left sword: high from her left, back across, low at the legs, and across the neck.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, far enough back that both swords stay in frame, and does not move, pan, tilt or zoom; her whole body, from head to feet, stays in frame the whole time. She starts in her fighting guard, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she steps in toward an imaginary opponent and makes four fast cuts in a row with her left sword, her right sword held up in guard: first down diagonally from high on her left, then straight back across at chest height, then low across at knee height as she drops into a lunge, then rising and cutting across at neck height. She ends with her left sword far out to her side, holds a moment, then returns to her guard and holds it, still, to the end of the shot. The cuts are fast and sharp. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a step, four fast blade whooshes in a quick rhythm, the last one rising, a breath out.
```

### 28 · HEADSMAN
- **In the game:** `Finish_Headsman`, 2.5 s. The left sword low at the legs, which drops the creature to its knees; then the right sword raised high and brought down on its neck.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, far enough back that both swords stay in frame, and does not move, pan, tilt or zoom; her whole body, from head to feet, stays in frame the whole time. She starts in her fighting guard, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she steps in toward an imaginary opponent and cuts her left sword low across at knee height; then she straightens, slowly raises her right sword high above her head with her arm fully stretched, holds it there for a heartbeat, and brings it straight down hard in front of her, ending in a deep lunge with the blade about one metre above the floor, the height of a kneeling man's neck. She holds a moment, then returns to her guard and holds it, still, to the end of the shot. The low cut and the last blow are fast and heavy. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a step, a low blade whoosh, a slow scrape of steel as the sword rises, a held breath, a heavy downward whoosh, a strong breath out.
```

### 29 · The slide dash, F
- **In the game:** `Skill_Slide`, on foot only: 13.1 m in 1.04 s with her blades out, cutting as she passes. The game stretches the slide, so a real one of about 3 m is right.
- **Video:** 16:9 · 1280 × 704 · 6 s · 145 frames · still camera from her side · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a smooth, polished light-grey floor and a seamless light-grey backdrop, evenly lit. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, far back on her right side and a little in front of her, and does not move, pan, tilt or zoom; she moves across the frame from left to right, and her whole body stays in frame the whole time. She starts in her fighting guard at the left of the frame, facing right, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she bursts into one fast running stride and drops into a long, low, feet-first slide along the smooth floor: her front leg stretched out ahead, her back leg bent under her, her body leaning back low, both swords held out to her sides just above the floor. After about three metres of sliding she springs straight back up onto her feet into her guard and holds it, still, to the end of the shot. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: two quick footsteps, a long hiss of a body sliding on a smooth floor, a whoosh of blades, a quick scuff as she springs up, a breath out.
```

### 30 · THREAD STEP, out (Q)
- **In the game:** `Skill_Soul`, 0.62 s: one long stride in a blink, down on her feet 6 m on, in her guard. Her soul stays where she stood. Today the clip is made from her run and a landing.
- **Video:** 16:9 · 1280 × 704 · 6 s · 145 frames · still camera from her side · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, far back on her right side and a little in front of her, and does not move, pan, tilt or zoom; she moves across the frame from left to right, and her whole body stays in frame the whole time. She starts in her fighting guard at the left of the frame, facing right, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out, and within the first half second she pushes off into one huge, low, leaping stride forward of about four metres, her body stretched long and level, both swords held back along her sides, and lands on both feet in a deep crouch, absorbing the landing, then rises straight into her guard and holds it, still, to the end of the shot. The leap is explosive. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a hard push-off, a rush of air, both feet landing with a soft thud, a breath out.
```

### 31 · THREAD STEP, the way back (Q again)
- **In the game:** `Soul_Back`, about 1 s. She is pulled back through the air to her soul, still facing the same way, and lands where she left it. Today the clip is made from her jump and a landing.
- **Video:** 16:9 · 1280 × 704 · 6 s · 145 frames · still camera from her side · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, far back on her right side and a little in front of her, and does not move, pan, tilt or zoom; she starts at the right of the frame, facing right, and her whole body stays in frame the whole time. She stands in her fighting guard, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out. Within the first half second she is yanked backwards off her feet, like a stunt performer pulled back on a wire tied at her chest: still facing right, she flies back about four metres through the air, low, her body leaning forward and her feet and arms trailing ahead of her, and lands on both feet at the left of the frame in a crouch, sliding a little, then rises into her guard and holds it, still, to the end of the shot. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a sudden whip of air, a rush of wind, both feet landing and skidding briefly on a hard floor, a breath out.
```

### 32 · Struck
- **In the game:** today there is no clip: the code tips her body away from a blow, further for a harder one. A real reaction would replace that.
- **Video:** 16:9 · 1280 × 704 · 6 s · 145 frames · still camera · negative A.
- **Keep:** both reactions, the blow from the front and the one from her left.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, far enough back that both swords stay in frame, and does not move, pan, tilt or zoom; her whole body, from head to feet, stays in frame the whole time. She stands in her fighting guard, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out. Within the first second a hard, unseen blow hits her from the front: her upper body snaps back, her arms fly up a little, and she staggers one step back before she finds her guard again. After a moment a second unseen blow hits her from her left side: her body twists to the right and she is pushed a step sideways, and again she recovers into her guard and holds it to the end of the shot. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a dull heavy thud of impact, a sharp breath forced out, scuffing steps as she staggers and recovers, a pause, a second thud, a breath, scuffing steps.
```

### 33 · Death
- **In the game:** `Death`, 3.7 s: she falls forward. Her swords are part of her hands in the game, so they stay in her hands.
- **Video:** 16:9 · 1280 × 704 · 8 s · 193 frames · still camera · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in an empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit, with soft shadows under her feet. She holds a one-handed sword with a plain dull-steel blade about 80 cm long in each hand. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, far enough back that both swords stay in frame, and does not move, pan, tilt or zoom; her whole body, from head to feet, stays in frame the whole time. She stands in her fighting guard, feet apart with her left foot forward, knees bent, both hands low at her hips, both blades angled up and out. Within the first second a heavy, unseen blow strikes her: her body arches, she staggers forward a step, sinks to her knees, and falls forward onto her front on the floor, her swords still in her hands, her head turned to one side, and she lies still to the end of the shot. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a dull heavy thud, a sharp breath forced out, a stumbling step, knees hitting the floor, a body falling onto a hard floor, a soft clank of blades, then silence.
```

---

## Flight, body only

The game flies her the EAGLE way you chose. Each phase is posed by code: the take-off, hovering, flying, flying fast, climbing, diving, banking and the landing. These videos give her body for each phase.

A person can't fly, so she hangs in a stunt flying harness on two thin wires; the wires are fine for the mocap. Her wings are added in Blender afterwards, beating in time with her body's rise and fall in the video. In these videos her swords stay on her back, as they do in the game's flight when no fight is near.

### 34 · Take-off
- **In the game:** Space held. A deep crouch, then two great wing beats lift her 6 m in 0.8 s.
- **Video:** 16:9 · 1280 × 704 · 6 s · 145 frames · still camera · negative A.
- **Keep:** the crouch, the spring, and the first second in the air.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, alone in a tall, empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit. Two sheathed swords are strapped crossed on her back, their handles standing up over her shoulders. She wears a stunt flying harness under her clothes, hung from two thin wires at her hips. The camera is fixed on a tripod at chest height, three-quarters in front of her from her right, far enough back to see two metres above her head, and does not move, pan, tilt or zoom; her whole body stays in frame the whole time. She stands at ease. Within the first half second she drops into a deep crouch with her arms swung back behind her, then springs straight up as hard as she can, arms sweeping forward and up, her body stretching long; the wires carry her on up to about one and a half metres above the floor, where she hangs with her legs straight below her and her toes pointed. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a short scuff as she crouches, a hard push-off, the whir of wire winches, a rush of air, a faint creak of the harness.
```

### 35 · Hovering (loop)
- **In the game:** in the air without going on. Upright and a little forward, legs hanging; her wings beat about 1.7 times a second, and her body bobs a little with each beat.
- **Video:** 16:9 · 1280 × 704 · 8 s · 193 frames · still camera · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, in a tall, empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit. Two sheathed swords are strapped crossed on her back, their handles standing up over her shoulders. She wears a stunt flying harness under her clothes, hung from two thin wires at her hips. The camera is fixed on a tripod at the height of her chest, three-quarters in front of her from her right, and does not move, pan, tilt or zoom; her whole body stays in frame the whole time. She hangs in the harness about two metres above the floor, hovering: upright and leaning a little forward, her arms hanging a little forward and out from her sides with soft elbows, her legs hanging below her with the knees a little bent and the toes pointing down. She bobs gently and evenly up and down, a little under twice a second, as if lifted by wing beats, her legs swinging a little with each lift. Her body stays in the middle of the frame. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a slow, even creak of the harness, soft rushes of air in a slow rhythm, quiet breathing.
```

### 36 · Flying (loop, with banking)
- **In the game:** flying on. Her body long and level, her chest lifted, her legs trailing; about three deep beats, one a second, then a glide of about 2.4 s on still wings, and again; banking into her turns, up to 45°.
- **Video:** 16:9 · 1280 × 704 · 8 s · 193 frames · still camera from her side · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, in a tall, empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit. Two sheathed swords are strapped crossed on her back, their handles standing up over her shoulders. She wears a stunt flying harness under her clothes, hung from thin wires at her hips. The camera is fixed on a tripod at the height of her body, far back on her right side and a little in front of her, and does not move, pan, tilt or zoom; she stays in the middle of the frame, and her whole body stays in frame the whole time. She hangs level in the harness, flying: her body long and almost level, tilted head-up a little, her chest lifted and her back slightly arched, her head up looking ahead, both arms straight along her sides and a little behind her, her legs together and trailing straight behind with the toes pointed. She rises and sinks gently about once a second for three beats, as if carried by deep wing beats, then glides still and steady for two or three seconds; then she banks gently to her left, levels out, and banks gently to her right. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a steady soft wind, slow deep rushes of air in rhythm, the faint creak of the harness.
```

### 37 · Flying fast (loop)
- **In the game:** Shift in flight. More level and streamlined, her arms tighter back, her legs straighter.
- **Video:** 16:9 · 1280 × 704 · 6 s · 145 frames · still camera from her side · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, in a tall, empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit. Two sheathed swords are strapped crossed on her back, their handles standing up over her shoulders. She wears a stunt flying harness under her clothes, hung from thin wires at her hips. The camera is fixed on a tripod at the height of her body, far back on her right side and a little in front of her, and does not move, pan, tilt or zoom; she stays in the middle of the frame, and her whole body stays in frame the whole time. She hangs level in the harness, flying fast: her body straight and level, streamlined like a dart, her head tucked a little, both arms pressed straight back along her sides, her legs together and straight behind her, toes pointed; a strong wind from in front of her ripples her clothes. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a strong roaring wind, her clothes flapping fast.
```

### 38 · Climbing (loop)
- **In the game:** flying up. Her body tilted up steeply (about 45°), chest leading, beating about once a second without gliding.
- **Video:** 16:9 · 1280 × 704 · 6 s · 145 frames · still camera from her side · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, in a tall, empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit. Two sheathed swords are strapped crossed on her back, their handles standing up over her shoulders. She wears a stunt flying harness under her clothes, hung from thin wires at her hips. The camera is fixed on a tripod at the height of her body, far back on her right side and a little in front of her, and does not move, pan, tilt or zoom; her whole body stays in frame the whole time. She hangs in the harness, flying steeply upward: her body tilted up at about forty-five degrees, chest leading, her head up looking ahead and up, her arms held down by her hips and a little back with soft elbows, her legs together and trailing below and behind her, the knees a little bent. She surges upward in time with deep, strong wing beats, about one each second, the wires lifting her a little higher with each. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: strong rhythmic rushes of air, about one each second, the creak of the harness, effortful breathing.
```

### 39 · Diving (loop)
- **In the game:** flying down. Head first, a little past level, streamlined.
- **Video:** 16:9 · 1280 × 704 · 6 s · 145 frames · still camera from her side · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, in a tall, empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit. Two sheathed swords are strapped crossed on her back, their handles standing up over her shoulders. She wears a stunt flying harness under her clothes, hung from thin wires at her hips. The camera is fixed on a tripod at the height of her body, far back on her right side and a little in front of her, and does not move, pan, tilt or zoom; she stays in the middle of the frame, and her whole body stays in frame the whole time. She hangs in the harness, diving: her body straight and streamlined, tilted head-down a little past level, her head forward, both arms pressed straight back along her sides, her legs together and straight, toes pointed; a strong wind from below ripples her clothes. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a rising, roaring wind, her clothes flapping fast.
```

### 40 · Landing
- **In the game:** a flight's end. She lands as a bird of prey does: her wings cupped forward to brake, her feet reaching, then the crouch as she lands.
- **Video:** 16:9 · 1280 × 704 · 6 s · 145 frames · still camera · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, standing on a platform about two metres high at the top of the frame, in a tall, empty motion-capture studio with a seamless light-grey floor and backdrop, evenly lit. Two sheathed swords are strapped crossed on her back, their handles standing up over her shoulders. The camera is fixed on a tripod, three-quarters in front of her from her right, far enough back to see the platform and the floor below it; it does not move, pan, tilt or zoom, and her whole body stays in frame the whole time. Within the first half second she steps off and drops, leaning back a little, her legs reaching forward and down to meet the floor and her arms forward and out to her sides; she lands on both feet and sinks deep at the knees to absorb it, her body bowing forward over her knees, then rises and stands at ease. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a step off a hard edge, a short rush of air, a firm thud of both feet landing, a breath out, cloth settling.
```

---

## Riding

The game rides the REINS way:
- Ctrl a walk, W a canter, Shift a gallop;
- A and D turn the horse, S stops it and then backs it;
- Space a leap; G gets on and down.

Her pose on the horse is made by code today. These videos give a real rider's motion. Any calm horse will do: the game's horses are their own models (CAUCASIAN, FIRE and FROST on the rings).

The camera stays on the horse's left side, so her right leg is hidden behind the horse; that's normal for riding mocap. Her swords are left out here: they don't change the riding, and they'd give the video one more thing to get wrong.

### 41 · Getting on (G)
- **In the game:** G beside a horse. Today the code moves her from the ground into the saddle.
- **Video:** 16:9 · 1280 × 704 · 8 s · 193 frames · still camera · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, in an empty indoor riding arena with light sand footing and plain pale walls, evenly lit, beside a calm bay horse with a plain saddle, stirrups and bridle that stands still. She stands on the horse's left side by its shoulder. The camera is fixed on a tripod at chest height, in front of the horse and off to its left, three-quarters on, far enough back that the whole horse and her whole body stay in frame; it does not move, pan, tilt or zoom. Within the first second she takes one step, springs up and vaults lightly into the saddle without using the stirrup, swinging her right leg over the horse's back; she lands seated, finds both stirrups with her feet, gathers the reins in both hands and sits tall, still, to the end of the shot. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a step in sand, a light spring, the creak of the saddle as she lands in it, a stirrup clink, the horse's quiet snort, the reins gathered.
```

### 42 · On a standing horse, and backing (S)
- **In the game:** sitting a horse that stands still (loop); S backs it.
- **Video:** 16:9 · 1280 × 704 · 10 s · 241 frames · still camera · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, sitting in the saddle of a calm bay horse with a plain saddle, stirrups and bridle that stands still in an empty indoor riding arena with light sand footing and plain pale walls, evenly lit. The camera is fixed on a tripod at chest height, in front of the horse and off to its left, three-quarters on, far enough back that the whole horse and her whole body stay in frame; it does not move, pan, tilt or zoom. She sits tall with the reins in both hands before her, heels down, back straight, shifting her weight a little and looking left and right. After a few seconds she sits back a little and the horse takes four slow steps backwards while her hands stay low and steady on the reins; then it stands still again and she sits tall to the end of the shot. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: a horse's quiet breathing, the creak of the saddle and leather, four slow hoof steps backwards in sand, a soft snort.
```

### 43 · Riding at a walk (Ctrl, loop)
- **Video:** 16:9 · 1280 × 704 · 8 s · 193 frames · travelling camera · negative B.

```text
A tracking shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, riding a calm bay horse with a plain saddle, stirrups and bridle at a relaxed walk along an empty indoor riding arena with light sand footing and plain pale walls, evenly lit. The camera travels smoothly beside them at their speed, at her chest height, on the horse's left side and a little in front, keeping the whole horse and her whole body in frame at the same size. She sits upright and relaxed, her hips following the horse's steps, her upper body still, her hands low and steady on the reins, her heels down. They are already walking in the first frame and keep an even pace to the end. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: slow, even hoofbeats in sand, the creak of the saddle, the horse's breathing.
```

### 44 · Riding at a canter (W, loop)
- **Video:** 16:9 · 1280 × 704 · 8 s · 193 frames · travelling camera · negative B.

```text
A tracking shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, riding a calm bay horse with a plain saddle, stirrups and bridle at a steady canter along an empty indoor riding arena with light sand footing and plain pale walls, evenly lit. The camera travels smoothly beside them at their speed, at her chest height, on the horse's left side and a little in front, keeping the whole horse and her whole body in frame at the same size. She sits deep in the saddle, her hips rocking with each stride, her upper body leaning slightly forward and steady, her hands low and steady on the reins, her heels down. They are already cantering in the first frame and keep an even pace to the end. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: rolling three-beat hoofbeats in sand, the creak of the saddle, the horse's breathing in time.
```

### 45 · Riding at a gallop (Shift, loop)
- **Video:** 16:9 · 1280 × 704 · 8 s · 193 frames · travelling camera · negative B.

```text
A tracking shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, riding a bay horse with a plain saddle, stirrups and bridle at a flat-out gallop along a long sand track in an empty indoor riding arena with plain pale walls, evenly lit. The camera travels smoothly beside them at their speed, at her chest height, on the horse's left side and a little in front, keeping the whole horse and her whole body in frame at the same size. She rides up out of the saddle in a forward seat like a jockey: leaning far forward over the horse's neck, her hands forward on the reins along its neck, her knees bent, her heels down, her head up looking ahead. They are already galloping in the first frame and keep the pace to the end. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: fast drumming hoofbeats, the horse's hard breathing, wind rushing, leather creaking.
```

### 46 · A leap on horseback (Space)
- **In the game:** Space while riding. Over the gaps in the rings.
- **Video:** 16:9 · 1280 × 704 · 8 s · 193 frames · travelling camera · negative B.

```text
A tracking shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, riding a bay horse with a plain saddle, stirrups and bridle at a gallop along a long sand track in an empty indoor riding arena with plain pale walls, evenly lit, toward a wide, shallow ditch across the track. The camera travels smoothly beside them at their speed, at her chest height, on the horse's left side and a little in front, keeping the whole horse and her whole body in frame at the same size. The horse jumps the ditch: as it takes off she rises out of the saddle and folds forward with it, her hands moving forward along its neck, her heels down; as it lands she sits back a little to absorb it, and they gallop on. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: fast hoofbeats, a sudden hush in the air, a heavy double thud as the horse lands, hoofbeats going on.
```

### 47 · Stopping the horse (S)
- **Video:** 16:9 · 1280 × 704 · 8 s · 193 frames · travelling camera · negative B.

```text
A tracking shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, riding a calm bay horse with a plain saddle, stirrups and bridle at a canter along an empty indoor riding arena with light sand footing and plain pale walls, evenly lit. The camera travels smoothly beside them at their speed, at her chest height, on the horse's left side and a little in front, keeping the whole horse and her whole body in frame at the same size, and slows and stops with them. Halfway through she sits deep, leans her upper body back and closes her hands on the reins; the horse slows from a canter to a halt in a few strides, and she sits tall as it stands still to the end of the shot. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: three-beat hoofbeats slowing to a stop in sand, the creak of the saddle, the horse's snort.
```

### 48 · Getting down (G)
- **In the game:** G. Today the code moves her from the saddle to the ground.
- **Video:** 16:9 · 1280 × 704 · 8 s · 193 frames · still camera · negative A.

```text
A full-body shot of a strong, athletic woman in her late twenties, about 1.80 m tall, with dark hair in a tight bun, wearing a fitted black long-sleeve top, fitted black leggings and flat black training shoes, with a bright red band on her right wrist and another on her right ankle, sitting in the saddle of a calm bay horse with a plain saddle, stirrups and bridle that stands still in an empty indoor riding arena with light sand footing and plain pale walls, evenly lit. The camera is fixed on a tripod at chest height, in front of the horse and off to its left, three-quarters on, far enough back that the whole horse and her whole body stay in frame; it does not move, pan, tilt or zoom. Within the first second she takes both feet out of the stirrups, swings her right leg over the horse's back and drops down to the ground on its left side, landing on both feet with bent knees, then steps away from the horse and stands, still, to the end of the shot. Everything happens at real speed, not slow motion.
```
Audio:
```text
Clean studio foley, no music, no voice: the creak of the saddle, a soft thud of both feet landing in sand, a step, the horse's quiet snort.
```

---

Sources for LTX 2.3's rules (sizes divisible by 32, frame counts of 8n + 1, audio without speech weaker, the distilled model at CFG 1): [the LTX-2.3 model card](https://huggingface.co/Lightricks/LTX-2.3) and [ComfyUI's LTX-2.3 guide](https://docs.comfy.org/tutorials/video/ltx/ltx-2-3.md). The game's facts are from `game/src` as of 2026-12-01: `NyxaraKit.cpp` (the combos, the finishing kills, F, Q, E), `NyxaraFlight.h` (EAGLE), `NyxaraHorse.h` and `NyxaraRide.h` (riding), `AscentGrowth.cpp` (each gear's combo), and the kit's own list of her clips with their lengths.
