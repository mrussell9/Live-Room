#!/bin/zsh
# A Solo or Small room's whole catalogue, from the room file to the app's copy (docs/rooms-plan.md step A3).
#
#   art/room_build.sh <room file key: solo2|small> <raw dir> <app dir> <preview band: solo|small> [samples] [grade strength]
#
# Resumable: each step leaves <raw dir>/steps/<step>.done and is skipped next time; the catalogue's layers skip
# themselves (art/stage_catalogue.py), so a run stopped mid-layer starts again where it was. Between steps it waits
# while the band's installed app is running (Blender itself also waits between pictures). Steps:
#   order      geometry: the draw order from the real overlaps, the safe frame, name tags   (checks/order.json, cover.txt)
#   plate      the empty room, 6000 x 3600                                                   (plate16.png, plate.png, ...)
#   floor      the places' floor patches
#   catalogue  every piece in every spot (stage_catalogue.py's catalogue job)
#   pedals     the floor pedals: curves, fit, bodies, chains and truth at every place (art/floor_pedals.py)
#   grade      the built-in amp's neutral grade (art/stage_grade.py on the first amp spot's nam_plain_2x12)
#   post       the app's copy (art/floor_pedals_post.py): lifted, graded, paint layers, stage.json's pedals block
#   finish     plate, floor patches, credits into the app's copy; preview.jpg; the catalogue check
# A build tool in art/, never part of the app.
set -e
ROOM=$1; RAW=${2:A}; APP=${3:A}; BAND=$4; SAMPLES=${5:-128}; STRENGTH=${6:-1.0}
REPO=${0:A:h:h}
BL=/Applications/Blender.app/Contents/MacOS/Blender
PY=/Applications/Blender.app/Contents/Resources/3.6/python/bin/python3.10
mkdir -p $RAW/steps
export LIVEROOM_STAGE_ROOM=$ROOM
export LIVEROOM_CHECK_SOFT=1      # (the live room's overhead and multicore leads run into a smaller room's walls; they are hidden there)
cd $REPO

wait_app() {
  while ps -axo command | grep "/Contents/MacOS/Live Room" | grep -v grep | grep -v build-drums >/dev/null; do
    echo "PAUSED $(date +%T): the band's app is running"; sleep 30
  done
}
step() {      # step <name> <command...>
  local name=$1; shift
  if [[ -e $RAW/steps/$name.done ]]; then echo "STEP $name: done before"; return; fi
  wait_app
  local t0=$SECONDS
  echo "STEP $name: $(date +%T)"
  "$@" > $RAW/steps/$name.log 2>&1 || { echo "STEP $name FAILED: $RAW/steps/$name.log"; tail -5 $RAW/steps/$name.log; exit 1; }
  grep -q "^Error: Python" $RAW/steps/$name.log && { echo "STEP $name FAILED (python): $RAW/steps/$name.log"; grep -A3 "^Error" $RAW/steps/$name.log; exit 1; }
  echo "STEP $name: $(( SECONDS - t0 )) s"
  touch $RAW/steps/$name.done
}
places() { $PY -c "import json,sys; print(','.join(st['id'] for st in json.load(open('art/stage/$ROOM.json'))['stations'] if any(s['kind']=='stand' for s in st['spots'])))"; }
PLACES=$(places)
pedal_jobs=(curves fit)
for p in ${(s:,:)PLACES}; do pedal_jobs+=(bodies:$p chains:$p truth:$p); done

step order     $BL -b --factory-startup -P art/stage_catalogue.py -- $RAW $SAMPLES 1.0 GPU order
step plate     $BL -b --factory-startup -P art/stage_catalogue.py -- $RAW $SAMPLES 1.0 GPU plate floor
step catalogue $BL -b --factory-startup -P art/stage_catalogue.py -- $RAW $SAMPLES 1.0 GPU catalogue
step pedals    $BL -b --factory-startup -P art/floor_pedals.py -- $RAW $SAMPLES GPU $RAW $pedal_jobs
grade() {     # strength "match": as strong as the Big room's own grade (the blue over red of its applied gain), not a
               # full correction: in a warm room a black made fully neutral reads navy (A2's Solo 2x12)
  local G=$RAW/grade; local ref=$(ls -d $RAW/layers/*.amp | head -1); ref=${ref:t}
  rm -rf $G; mkdir -p $G/layers/$ref
  cp $RAW/layers/$ref/nam_plain_2x12.png $G/layers/$ref/
  local s=$STRENGTH
  if [[ $s == match ]]; then
    s=$($PY -c "
import sys, json, math; sys.path.insert(0, 'art'); import numpy as np, pngio
a = pngio.read('$G/layers/$ref/nam_plain_2x12.png'); v = a[..., :3][a[..., 3] > 250]; v = v[v.mean(1) < 40] / 255.0
lin = np.where(v <= .04045, v / 12.92, ((v + .055) / 1.055) ** 2.4).mean(0)
big = json.load(open('Assets/stage/catalogue/stage.json'))['pedals']['tint']['grade']['gain']
print(round(min(1.0, math.log(big[2] / big[0]) / math.log(lin[0] / lin[2])), 3))")
    echo "GRADE strength $s (the Big room's blue over red, $ref/nam_plain_2x12)"
  fi
  $PY art/stage_grade.py $G $s $ref/nam_plain_2x12
}
step grade     grade
step post      $BL -b --factory-startup -P art/floor_pedals_post.py -- $RAW $RAW $RAW $RAW/grade/grade.json $PLACES $APP
finish() {
  $PY -c "import json; l = json.load(open('$RAW/curves.json'))['lift']; assert l == 0, 'a lifted room: its plate must be lifted too (art/brighten.py)'"
  cp $RAW/plate.png $RAW/plate.jpg $RAW/plate@75.png $RAW/credits.json $APP/
  cp $RAW/grade/grade.json $APP/
  rm -rf $APP/floor; cp -R $RAW/floor $APP/floor
  $PY art/stage_preview.py $APP $BAND
  $PY art/catalogue_check.py $APP $RAW
}
step finish    finish
echo "BUILT $APP: $(du -sh $APP | cut -f1)"
