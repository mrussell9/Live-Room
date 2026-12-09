#!/usr/bin/env python3
"""Writes ../stage.html (static HTML, no script in the output). Run: python3 build_stage.py
Design source for the Stage tab mockups; the spec is Design/03-stage.md, revision P (2026-12-08): the photoreal Stage
(fixed places, name tags in the room, the band strip under it, Stands at, free places offered, not in the room).
The stage 3b screens (marker lanes and leaders) are in git history."""
import os

CSS = '\n  /* ---------- Mockup scaffolding only (prefix mk-). Not part of the design system. ---------- */\n  html, body { margin: 0; background: #060606; }\n  body { padding: 24px 0 80px; }\n  .mk-cap { width: 1440px; margin: 44px auto 8px; font-size: 12px; color: var(--lr-text-2); line-height: 1.45; }\n  .mk-cap b { color: var(--lr-text-1); font-weight: 600; font-size: 13px; margin-right: 8px; }\n  .mk-cap:first-of-type { margin-top: 0; }\n  .mk-screen { width: 1440px; height: 900px; margin: 0 auto; position: relative; display: flex; flex-direction: column; overflow: hidden; outline: 1px solid #333; }\n  .mk-macbar { height: 24px; flex: none; display: flex; align-items: center; padding: 0 14px; background: #1d1d1d; color: #e8e8e8; font-size: 13px; border-bottom: 1px solid #000; }\n  .mk-macbar > span { padding: 0 9px; height: 22px; display: flex; align-items: center; }\n  .mk-macbar > span.app { font-weight: 600; }\n  .mk-macbar .right { margin-left: auto; color: #cfcfcf; }\n  .mk-window { flex: 1; display: flex; flex-direction: column; min-height: 0; }\n  .mk-body { flex: 1; display: flex; min-height: 0; }\n  .mk-main { flex: 1; display: flex; flex-direction: column; min-width: 0; background: var(--lr-bg-1); }\n  .mk-logo { width: 18px; height: 18px; margin: 0 10px 0 70px; flex: none; }\n  .mk-master { display: flex; align-items: center; gap: 6px; }\n  .mk-master__meter { width: 132px; padding-right: 8px; }\n  .mk-master__meter .lr-scale { margin-top: 3px; }\n  .mk-steps { width: 1440px; margin: 12px auto 0; display: flex; gap: 12px; align-items: stretch; }\n  .mk-steps > .lr-window { flex: 1 1 0; display: flex; flex-direction: column; min-width: 0; }\n  .mk-arrow { align-self: center; flex: none; color: var(--lr-text-3); }\n  .mk-float { position: absolute; z-index: 20; }\n\n  /* ---------- Stage components (prefix st-). Built from tokens only. ---------- */\n  /* The room: the render, toned down to sit in neutral chrome, with the players\' gear standing in it. */\n  .st-room { position: relative; flex: 1 1 auto; min-height: 0; overflow: hidden; background: var(--lr-bg-0); }\n  .st-room__world { position: absolute; left: 0; top: 0; width: 1572px; height: 786px; transform-origin: 0 0; }\n  .st-room__img { position: absolute; inset: 0; background: linear-gradient(var(--lr-bg-4) 0 45%, var(--lr-bg-3) 45% 100%); }\n  .st-room__img::after { content: ""; position: absolute; inset: 0; background: url(../../Assets/room.jpg) center / 100% 100% no-repeat; filter: saturate(.42) brightness(.46) contrast(1.06); }\n  .st-room__world img { position: absolute; filter: saturate(.8) brightness(.8); }\n  .st-room__world img.is-standby { filter: grayscale(1) brightness(.62); opacity: .6; }\n  .st-shadow { position: absolute; height: 22px; border-radius: 50%; background: radial-gradient(closest-side, rgba(0,0,0,.5), rgba(0,0,0,0)); }\n  .st-ring { position: absolute; height: 34px; border-radius: 50%; border: 1px solid var(--lr-sel); background: var(--lr-sel-fill); }\n  .st-room__shade { position: absolute; inset: 0; pointer-events: none;\n    background: linear-gradient(to bottom, rgba(18,18,18,.85) 0, rgba(18,18,18,0) 70px),\n                linear-gradient(to right, rgba(18,18,18,.55) 0, rgba(18,18,18,0) 110px),\n                linear-gradient(to left, rgba(18,18,18,.55) 0, rgba(18,18,18,0) 110px); }\n  .st-room__corner { position: absolute; left: 8px; top: 6px; display: flex; align-items: center; gap: 6px; font-size: var(--lr-fs-s); color: var(--lr-text-3); }\n  .st-room__corner--r { left: auto; right: 8px; }\n\n  /* Player marker: a header and one compact channel strip per instrument, standing on the floor in front of the player\'s gear. */\n  .st-marker { --lr-id: var(--lr-id-other); position: absolute; width: 340px; background: var(--lr-bg-2); border: 1px solid var(--lr-line); border-left: 3px solid var(--lr-id); border-radius: var(--lr-r); box-shadow: 0 6px 16px rgba(0,0,0,.5); }\n  .st-marker__head { display: flex; align-items: center; gap: var(--lr-s3); height: var(--lr-h); padding: 0 var(--lr-s3); background: var(--lr-bg-3); border-bottom: 1px solid var(--lr-line); font-size: var(--lr-fs-s); color: var(--lr-text-3); white-space: nowrap; }\n  .st-marker__name { font-size: var(--lr-fs-l); font-weight: var(--lr-fw-bold); color: var(--lr-text-1); }\n  .st-marker__head svg { flex: none; }\n  .st-marker .lr-strip--row { border-left: 0; border-bottom: 0; padding-left: var(--lr-s3); }\n  .st-marker .lr-strip--row .lr-plate { padding-left: 0; }\n  .st-marker .lr-strip--row .lr-plate__name { font-weight: var(--lr-fw-med); }\n  .st-inst + .st-inst { border-top: 1px solid var(--lr-line-soft); }\n  .st-inst.is-recording { background: linear-gradient(var(--lr-rec-wash), var(--lr-rec-wash)); }\n  .st-inst.is-standby > * { opacity: .5; }\n  .st-inst.is-selected { background: var(--lr-bg-3); box-shadow: inset 0 0 0 1px var(--lr-sel); }\n  .st-inst.is-muted .st-sound { opacity: .45; }\n  .st-live { width: 8px; height: 8px; border-radius: 50%; flex: none; background: var(--lr-bg-0); box-shadow: inset 0 0 0 1px var(--lr-tick); }\n  .st-live.is-on { background: var(--lr-mon); box-shadow: none; }\n  .st-live.is-fixed { visibility: hidden; }\n  .st-sound { display: flex; align-items: center; gap: var(--lr-s3); height: 17px; margin-top: -2px; padding: 0 var(--lr-s3) 3px 20px; font-size: var(--lr-fs-s); color: var(--lr-text-3); white-space: nowrap; overflow: hidden; }\n  .st-sound > span:first-child { overflow: hidden; text-overflow: ellipsis; }\n  .st-sound .lr-dot { width: 6px; height: 6px; }\n  .st-sound__note { margin-left: auto; color: var(--lr-text-1); font-weight: var(--lr-fw-bold); }\n  .st-marker.is-selected { background: var(--lr-bg-3); outline: 1px solid var(--lr-sel); }\n  .st-marker.is-selected .st-marker__head { background: var(--lr-bg-5); }\n  .st-marker--narrow { width: 196px; }\n  .st-marker--narrow .lr-strip--row .lr-meter { flex: 0 0 44px; }\n  .st-grip { width: 8px; height: 10px; flex: none; background: radial-gradient(circle, var(--lr-text-3) 1px, transparent 1.2px) 0 0 / 4px 4px; }\n  .st-cents { position: relative; width: 64px; height: 6px; background: var(--lr-bg-0); border: 1px solid var(--lr-line-soft); flex: none; }\n  .st-cents::before { content: ""; position: absolute; left: 50%; top: -2px; bottom: -2px; width: 1px; background: var(--lr-tick); }\n  .st-cents::after { content: ""; position: absolute; top: 0; bottom: 0; width: 3px; margin-left: -1px; left: calc(var(--pos, .5) * 100%); background: var(--lr-mon); }\n\n  /* Toolbar bits */\n  .st-beats { display: inline-flex; gap: 3px; margin: 0 var(--lr-s2); }\n  .st-beats i { width: 7px; height: 7px; border-radius: 50%; background: var(--lr-bg-0); box-shadow: inset 0 0 0 1px var(--lr-line-soft); }\n  .st-beats i.is-on { background: var(--lr-lit); box-shadow: none; }\n  .st-record { padding: 0 14px; font-size: var(--lr-fs-m); min-width: 132px; }\n  .st-edited { width: 5px; height: 5px; border-radius: 50%; background: var(--lr-text-2); flex: none; }\n\n  /* Inspector */\n  .st-insp { width: 300px; flex: none; border-left: 1px solid var(--lr-line); overflow: hidden; }\n  .st-insp .lr-row > label { flex-basis: 70px; }\n  .st-insp .lr-section:first-of-type { border-top: 0; }\n  .st-insp .lr-strip--row { border-left-width: 3px; }\n  .st-insp__who { display: flex; align-items: center; gap: var(--lr-s3); padding: var(--lr-s3) var(--lr-s4); border-bottom: 1px solid var(--lr-line); border-left: 3px solid var(--lr-id); background: var(--lr-bg-3); }\n  .st-insp__list .st-inst { border-bottom: 1px solid var(--lr-line-soft); }\n  .st-insp__list .st-inst + .st-inst { border-top: 0; }\n  .st-insp__list .lr-strip--row { border-left: 0; border-bottom: 0; padding-left: var(--lr-s4); }\n  .st-insp__list .lr-strip--row .lr-plate { padding-left: 0; }\n  .st-insp__list .lr-strip--row .lr-fader { flex: 0 1 56px; }\n  .st-chain { display: flex; align-items: center; padding: var(--lr-s2) 0; }\n  .st-chain .lr-slot { flex: 0 1 auto; min-width: 0; padding: 0 5px; }\n  .st-chain .lr-slot.is-sel { box-shadow: inset 0 0 0 1px var(--lr-sel); }\n  .st-chain i { flex: 1 1 4px; min-width: 4px; height: 1px; background: var(--lr-tick); }\n  .st-mixrow { display: grid; grid-template-columns: 78px 1fr 62px; gap: var(--lr-s3); align-items: center; height: 20px; font-size: var(--lr-fs-s); }\n  .st-mixrow .lr-slot { height: 16px; }\n  .st-foot { margin-top: auto; display: flex; gap: var(--lr-s2); padding: var(--lr-s3) var(--lr-s4); border-top: 1px solid var(--lr-line); background: var(--lr-bg-3); }\n\n  /* Lower zone: Drum kit */\n  .st-lower { flex: none; display: flex; flex-direction: column; border-top: 1px solid var(--lr-line); background: var(--lr-bg-2); }\n  .st-lower__head { display: flex; align-items: stretch; height: var(--lr-h); background: var(--lr-bg-3); border-bottom: 1px solid var(--lr-line); font-size: var(--lr-fs-s); }\n  .st-lower__head > .r { margin-left: auto; display: flex; align-items: center; gap: var(--lr-s4); padding-right: var(--lr-s3); color: var(--lr-text-3); }\n  .st-lower__body { flex: 1; display: flex; min-height: 0; }\n  .st-col { display: flex; flex-direction: column; min-width: 0; border-right: 1px solid var(--lr-line); }\n  .st-col:last-child { border-right: 0; }\n  .st-col__title { height: 20px; flex: none; display: flex; align-items: center; gap: var(--lr-s3); padding: 0 var(--lr-s4); font-size: var(--lr-fs-s); font-weight: var(--lr-fw-bold); color: var(--lr-text-2); border-bottom: 1px solid var(--lr-line-soft); white-space: nowrap; }\n  .st-col__title .w { font-weight: var(--lr-fw); color: var(--lr-text-3); margin-left: auto; }\n  .st-art { display: grid; grid-template-columns: 112px 1fr auto auto auto; gap: var(--lr-s2) var(--lr-s3); align-items: center; padding: 0 var(--lr-s4); height: 24px; border-bottom: 1px solid var(--lr-line-soft); font-size: var(--lr-fs-s); white-space: nowrap; }\n  .st-art.is-learning { background: var(--lr-sel-row); }\n  .st-note { display: inline-flex; align-items: center; height: 16px; padding: 0 5px; margin-right: 3px; background: var(--lr-bg-0); border: 1px solid var(--lr-line-soft); border-radius: var(--lr-r); color: var(--lr-text-1); font-size: var(--lr-fs-s); }\n  .st-note.is-new { border-color: var(--lr-sel); }\n  .st-btn-s { height: var(--lr-h-s); padding: 0 var(--lr-s3); }\n  .st-pedal { position: relative; width: 26px; flex: none; background: var(--lr-bg-0); border: 1px solid var(--lr-line-soft); }\n  .st-pedal__fill { position: absolute; left: 0; right: 0; top: 0; height: calc(var(--pos) * 100%); background: var(--lr-bg-5); border-bottom: 2px solid var(--lr-text-1); }\n  .st-pedal__zones { position: relative; flex: 1; font-size: var(--lr-fs-s); color: var(--lr-text-2); }\n  .st-pedal__zones span { position: absolute; left: 0; right: 0; top: calc(var(--at) * 100%); height: 1px; background: var(--lr-tick); }\n  .st-pedal__zones span b { position: absolute; left: 6px; top: 3px; font-weight: var(--lr-fw); white-space: nowrap; }\n  .st-pedal__zones span em { position: absolute; right: 0; top: -8px; font-style: normal; color: var(--lr-text-3); background: var(--lr-bg-2); padding-left: 4px; }\n  .st-pedal__zones span.is-now b { color: var(--lr-text-1); font-weight: var(--lr-fw-bold); }\n\n  /* Sheets and popovers */\n  .st-sheet__body { display: flex; min-height: 0; flex: 1; }\n  .st-sheet__nav { width: 190px; flex: none; background: var(--lr-bg-1); border-right: 1px solid var(--lr-line); padding: var(--lr-s2) 0; }\n  .st-sheet__page { flex: 1; padding: var(--lr-s5) var(--lr-s6); min-width: 0; }\n  .st-sheet__page .lr-row > label { flex-basis: 84px; }\n  .st-sheet__foot { display: flex; align-items: center; gap: var(--lr-s3); justify-content: flex-end; padding: var(--lr-s4) var(--lr-s5); border-top: 1px solid var(--lr-line); background: var(--lr-bg-3); }\n  .st-inrow { white-space: nowrap; display: grid; grid-template-columns: 14px 62px 1fr 40px; gap: var(--lr-s4); align-items: center; height: 22px; padding: 0 var(--lr-s3); font-size: var(--lr-fs-s); border-bottom: 1px solid var(--lr-line-soft); }\n  .st-inrow.is-selected { background: var(--lr-sel-row); color: var(--lr-text-1); }\n  .st-radio { width: 10px; height: 10px; border-radius: 50%; background: var(--lr-bg-0); border: 1px solid var(--lr-tick); }\n  .st-radio.is-on { background: var(--lr-lit); box-shadow: inset 0 0 0 2px var(--lr-bg-0); border-color: var(--lr-lit); }\n  .st-inwell { background: var(--lr-bg-1); border: 1px solid var(--lr-line-soft); }\n  .st-step { display: flex; align-items: center; gap: var(--lr-s3); height: var(--lr-h); padding: 0 var(--lr-s4); background: var(--lr-bg-3); border-bottom: 1px solid var(--lr-line); font-size: var(--lr-fs-s); color: var(--lr-text-3); }\n  .st-step b { color: var(--lr-text-1); font-weight: var(--lr-fw-bold); font-size: var(--lr-fs-l); }\n  .st-step .n { margin-left: auto; }\n  .st-types { display: grid; grid-template-columns: repeat(3, 1fr); gap: var(--lr-s2); }\n  .st-type { white-space: nowrap; display: flex; flex-direction: column; align-items: center; justify-content: flex-end; gap: var(--lr-s2); height: 76px; padding: var(--lr-s2); background: var(--lr-bg-4); border: 1px solid var(--lr-line-ctl); border-radius: var(--lr-r); font-size: var(--lr-fs-s); color: var(--lr-text-1); }\n  .st-type img { height: 46px; filter: saturate(.8) brightness(.9); }\n  .st-type.is-selected { background: var(--lr-bg-5); outline: 1px solid var(--lr-sel); }\n  .st-setrow { display: grid; grid-template-columns: 14px 20px 1fr 120px 52px; gap: var(--lr-s3); align-items: center; height: 24px; padding: 0 var(--lr-s4); font-size: var(--lr-fs-m); color: var(--lr-text-2); border-bottom: 1px solid var(--lr-line-soft); white-space: nowrap; }\n  .st-setrow.is-selected { background: var(--lr-sel-row); color: var(--lr-text-1); }\n  .st-setrow .nm { color: var(--lr-text-1); overflow: hidden; text-overflow: ellipsis; }\n  .st-setrow .dim { color: var(--lr-text-3); font-size: var(--lr-fs-s); overflow: hidden; text-overflow: ellipsis; }\n  .st-qr { width: 84px; height: 84px; flex: none; background:\n      conic-gradient(var(--lr-text-1) 25%, var(--lr-bg-0) 0 50%, var(--lr-text-1) 0 75%, var(--lr-bg-0) 0) 0 0 / 12px 12px,\n      var(--lr-bg-0); border: 4px solid var(--lr-text-1); }\n\n  /* ---------- Revision 2026-12-07: one home per setting ---------- */\n  .st-room { position: relative; overflow: hidden; background: var(--lr-bg-0); }\n  .st-room__img2 { position: absolute; background: url(../../Assets/room.jpg) center / 100% 100% no-repeat; filter: saturate(.42) brightness(.46) contrast(1.06); }\n  .st-room > img { position: absolute; filter: saturate(.8) brightness(.8); }\n  .st-room > img.is-standby { filter: grayscale(1) brightness(.62); opacity: .6; }\n  .st-room > img.st-amp { filter: saturate(.6) brightness(.55); }\n  .st-leaders { position: absolute; left: 0; top: 0; pointer-events: none; }\n  .st-ring--hover { border-color: var(--lr-text-3); background: rgba(255,255,255,.04); }\n  .st-marker.is-hover { outline: 1px solid var(--lr-text-3); }\n  .st-m2 { box-shadow: 0 4px 12px rgba(0,0,0,.45); }\n  .st-m2 .lr-strip--row .lr-meter { flex: 1 1 36px; max-width: 96px; margin-right: 6px; }\n  .st-m2 .lr-strip--row .lr-plate { flex: 1 1 48px; }\n  .st-m2 .lr-lbs { display: inline-flex; gap: 2px; }\n  .st-mixlink { display: inline-flex; align-items: center; gap: 4px; padding: 0 4px; height: 18px; border-radius: var(--lr-r); color: var(--lr-text-2); font-size: var(--lr-fs-s); }\n  .st-mixlink.is-warn { color: var(--lr-warn); }\n  .st-warnline { display: flex; align-items: center; gap: 6px; height: 17px; padding: 0 8px 2px 22px; font-size: var(--lr-fs-s); color: var(--lr-warn); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }\n  .st-warnline .lr-dot { width: 6px; height: 6px; flex: none; }\n  .st-warnline.is-bad { color: var(--lr-bad); } .st-warnline.is-grey { color: var(--lr-text-3); }\n  .st-warnline--head { padding-left: 8px; border-bottom: 1px solid var(--lr-line-soft); height: 19px; }\n  .st-inst.is-recording .st-warnline { background: none; }\n  .st-notice { position: absolute; left: 50%; top: 14px; transform: translateX(-50%); display: flex; align-items: center; gap: 6px; padding: 4px 10px; background: rgba(18,18,18,.85); border: 1px solid var(--lr-line-soft); border-radius: var(--lr-r-l); color: var(--lr-warn); font-size: var(--lr-fs-s); white-space: nowrap; }\n  .st-insp { width: 300px; flex: none; }\n  .st-listwrap { border-top: 1px solid var(--lr-line-soft); }\n  .st-list { display: flex; align-items: center; gap: 6px; height: 22px; padding: 0 8px 0 9px; border-left: 3px solid var(--lr-id); border-bottom: 1px solid var(--lr-line-soft); font-size: var(--lr-fs-s); }\n  .st-list__name { flex: 1; color: var(--lr-text-1); font-size: var(--lr-fs-m); }\n  .st-list .lr-dot { width: 6px; height: 6px; }\n  .st-list.is-selected { background: var(--lr-sel-row); }\n  .st-list--add { border-left-color: transparent; color: var(--lr-text-2); gap: 6px; }\n  .st-warntext { color: var(--lr-warn); }\n  .st-remove { color: var(--lr-bad); }\n  .st-srcmenu { position: absolute; z-index: 30; left: 62px; top: 228px; width: 236px; }\n  .st-emptycard { position: absolute; inset: 0; height: auto; }\n  .mk-cap b { margin-right: 6px; }\n'

ICONS = '<svg width="0" height="0" style="position:absolute"><defs>\n  <symbol id="i-gear" viewBox="0 0 16 16"><circle cx="8" cy="8" r="5.6" fill="none" stroke="currentColor" stroke-width="2.6" stroke-dasharray="2.3 2.1"/><circle cx="8" cy="8" r="3.6" fill="none" stroke="currentColor" stroke-width="2.2"/></symbol>\n  <symbol id="i-phone" viewBox="0 0 16 16"><path d="M5 1h6a1 1 0 0 1 1 1v12a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V2a1 1 0 0 1 1-1zm.5 2v9h5V3zM7 13v1h2v-1z" fill-rule="evenodd"/></symbol>\n  <symbol id="i-stop" viewBox="0 0 16 16"><rect x="3.5" y="3.5" width="9" height="9"/></symbol>\n  <symbol id="i-rec" viewBox="0 0 16 16"><circle cx="8" cy="8" r="5"/></symbol>\n  <symbol id="i-click" viewBox="0 0 16 16"><path d="M6 2h4l3 12H3zm.9 1.5L5 12h6L9.1 3.5zM7.4 10l3.9-6 1 .7L8.6 10z" fill-rule="evenodd"/></symbol>\n  <symbol id="i-prev" viewBox="0 0 16 16"><path d="M10 3 5 8l5 5V3z"/></symbol>\n  <symbol id="i-next" viewBox="0 0 16 16"><path d="m6 3 5 5-5 5V3z"/></symbol>\n  <symbol id="i-plus" viewBox="0 0 16 16"><path d="M7.2 3h1.6v4.2H13v1.6H8.8V13H7.2V8.8H3V7.2h4.2z"/></symbol>\n  <symbol id="i-window" viewBox="0 0 16 16"><path d="M2 3h12v10H2zm1.5 3v5.5h9V6z" fill-rule="evenodd"/></symbol>\n  <symbol id="i-tuner" viewBox="0 0 16 16"><path d="M5 1h1.5v5a1.5 1.5 0 0 0 3 0V1H11v5a3 3 0 0 1-2.25 2.9V15h-1.5V8.9A3 3 0 0 1 5 6z"/></symbol>\n  <symbol id="i-close" viewBox="0 0 16 16"><path d="m4.1 3 3.9 3.9L11.9 3 13 4.1 9.1 8l3.9 3.9-1.1 1.1L8 9.1 4.1 13 3 11.9 6.9 8 3 4.1z"/></symbol>\n  <symbol id="i-arrow" viewBox="0 0 16 16"><path d="M2 7.2h8.5L7.6 4.3l1.1-1.1L13.5 8l-4.8 4.8-1.1-1.1 2.9-2.9H2z"/></symbol>\n<symbol id="i-hp" viewBox="0 0 16 16"></symbol></defs></svg>'

MACBAR = '<div class="mk-macbar"><span>&#63743;</span><span class="app">Live Room</span><span>File</span><span>Edit</span><span>View</span><span>Track</span><span>Transport</span><span>Window</span><span>Help</span><span class="right lr-num">Sun 6 Dec&nbsp;&nbsp;20:14</span></div>'
SHELL_REC = '<div class="lr-bar lr-bar--shell" style="position:relative;padding-left:0">\n      <span class="lr-lights"><i></i><i></i><i></i></span>\n      <svg class="mk-logo" viewBox="0 0 18 18"><rect x="1.5" y="1.5" width="15" height="15" rx="3" fill="none" stroke="#e8e8e8" stroke-width="1.6"/><circle cx="9" cy="9" r="3" fill="#e5533d"/></svg>\n      <div class="lr-tabs"><div class="lr-tab is-current">Stage</div><div class="lr-tab">Mixes</div><div class="lr-tab">Studio</div></div>\n      <span class="lr-grow"></span>\n      <span class="lr-status" style="gap:8px"><i class="lr-dot lr-dot--rec"></i><span class="lr-t1" style="font-weight:600">Take 4</span><span>Quiet 8856</span><span class="lr-t1 lr-num">01:23</span></span><span class="lr-btn"><svg width="12" height="12"><use href="#i-stop"/></svg>Stop</span>\n      <span class="lr-sep"></span>\n      <span class="lr-status"><i class="lr-dot lr-dot--ok"></i>UMC1820 &middot; 48 kHz &middot; 5.8 ms</span>\n      <span class="lr-status" style="gap:3px"><svg width="14" height="14"><use href="#i-phone"/></svg>3</span>\n      <span class="lr-sep"></span>\n      <div class="mk-master">\n        <span class="lr-bar__label">Output</span>\n        <div class="mk-master__meter" style="width:132px">\n          <div class="lr-meter lr-meter--h"><i class="lr-meter__clip"></i><i class="lr-meter__ch" style="--lvl:.74;--peak:.86"></i><i class="lr-meter__ch" style="--lvl:.70;--peak:.84"></i></div>\n          <div class="lr-scale lr-scale--h"><span style="--at:0">60</span><span style="--at:.2">48</span><span style="--at:.4">36</span><span style="--at:.6">24</span><span style="--at:.8">12</span><span style="--at:1">0</span></div>\n        </div>\n        <span class="lr-led lr-led--limit">Lim</span>\n        <div class="lr-fader lr-fader--h" style="width:76px;--pos:.79"><i class="lr-fader__cap"></i></div>\n        <span class="lr-field lr-field--num" style="width:62px">&#8722;3.0<span class="lr-field__unit">dB</span></span>\n      </div>\n      <span class="lr-sep"></span>\n      <span class="lr-btn lr-btn--icon lr-btn--flat"><svg width="16" height="16"><use href="#i-gear"/></svg></span>\n    </div>'
SHELL_IDLE = '<div class="lr-bar lr-bar--shell" style="position:relative;padding-left:0">\n      <span class="lr-lights"><i></i><i></i><i></i></span>\n      <svg class="mk-logo" viewBox="0 0 18 18"><rect x="1.5" y="1.5" width="15" height="15" rx="3" fill="none" stroke="#e8e8e8" stroke-width="1.6"/><circle cx="9" cy="9" r="3" fill="#e5533d"/></svg>\n      <div class="lr-tabs"><div class="lr-tab is-current">Stage</div><div class="lr-tab">Mixes</div><div class="lr-tab">Studio</div></div>\n      <span class="lr-grow"></span>\n      <span class="lr-status"><i class="lr-dot"></i></span>\n      <span class="lr-sep"></span>\n      <span class="lr-status"><i class="lr-dot lr-dot--ok"></i>UMC1820 &middot; 48 kHz &middot; 5.8 ms</span>\n      <span class="lr-status" style="gap:3px"><svg width="14" height="14"><use href="#i-phone"/></svg>3</span>\n      <span class="lr-sep"></span>\n      <div class="mk-master">\n        <span class="lr-bar__label">Output</span>\n        <div class="mk-master__meter" style="width:132px">\n          <div class="lr-meter lr-meter--h"><i class="lr-meter__clip"></i><i class="lr-meter__ch" style="--lvl:.74;--peak:.86"></i><i class="lr-meter__ch" style="--lvl:.70;--peak:.84"></i></div>\n          <div class="lr-scale lr-scale--h"><span style="--at:0">60</span><span style="--at:.2">48</span><span style="--at:.4">36</span><span style="--at:.6">24</span><span style="--at:.8">12</span><span style="--at:1">0</span></div>\n        </div>\n        <span class="lr-led lr-led--limit">Lim</span>\n        <div class="lr-fader lr-fader--h" style="width:76px;--pos:.79"><i class="lr-fader__cap"></i></div>\n        <span class="lr-field lr-field--num" style="width:62px">&#8722;3.0<span class="lr-field__unit">dB</span></span>\n      </div>\n      <span class="lr-sep"></span>\n      <span class="lr-btn lr-btn--icon lr-btn--flat"><svg width="16" height="16"><use href="#i-gear"/></svg></span>\n    </div>'

# ---------------------------------------------------------------- helpers
M = "&#8722;"
ID = dict(v="var(--lr-id-vocals)", g="var(--lr-id-guitar)", b="var(--lr-id-bass)", d="var(--lr-id-drums)",
          k="var(--lr-id-keys)", o="var(--lr-id-other)")
IDHEX = dict(v="#c9a227", g="#e0823a", b="#4a86e8", d="#e0559a", k="#7cc36b", o="#9a9a9a")  # only for the leader lines' fallback

def mpos(db):
    return round(max(0, min(1, 1 + db / 60)), 3)

def hmeter(lvl, peak, clip=False, off=False):
    if off:
        return '<div class="lr-meter lr-meter--h is-off"><i class="lr-meter__clip"></i><i class="lr-meter__ch"></i><i class="lr-meter__ch"></i></div>'
    return (f'<div class="lr-meter lr-meter--h"><i class="lr-meter__clip{" is-on" if clip else ""}"></i>'
            f'<i class="lr-meter__ch" style="--lvl:{mpos(lvl)};--peak:{mpos(peak)}"></i><i class="lr-meter__ch" style="--lvl:{mpos(lvl-1.5)};--peak:{mpos(peak-1)}"></i></div>')

HEADPHONES = '<svg width="12" height="12" viewBox="0 0 16 16"><path d="M8 2.5a5.5 5.5 0 0 0-5.5 5.5v4.5h1.8V8a3.7 3.7 0 0 1 7.4 0v4.5h1.8V8A5.5 5.5 0 0 0 8 2.5z" fill="currentColor"/><rect x="2" y="9" width="3" height="5" rx="1" fill="currentColor"/><rect x="11" y="9" width="3" height="5" rx="1" fill="currentColor"/></svg>'

HEAD, ROW, LINE = 22, 26, 17

# ================================================================ revision P (2026-12-08): the photoreal Stage
# Everything below draws Design/03-stage.md revision P. The room picture is a PLACEHOLDER: the phase 0 proof plate
# (today's room and camera, build-art/proof/full/plate.jpg, copied small to ../img/stage-proof-plate.jpg). The places are
# the room brief's 14 stations (Design/research/studio-live-rooms.md 4.3), projected onto that plate by a rough fit,
# squeezed sideways because the proof room is narrower than the brief's. Gear pictures are today's sprites, house gear is
# drawn as simple shapes. Positions, sizes and art are not the design; the layout, tags, strip and states are.

CSS2 = r'''
  /* ---------- Revision P: the photoreal Stage ---------- */
  .pr-col { flex: 1; display: flex; flex-direction: column; min-width: 0; }
  .pr-room { position: relative; flex: 1 1 auto; min-height: 0; overflow: hidden; background: var(--lr-bg-0); }
  .pr-plate { position: absolute; background: url(img/stage-proof-plate.jpg) 0 0 / 100% 100% no-repeat; }
  .pr-fade { position: absolute; pointer-events: none; }
  .pr-room > img, .pr-room > svg.pr-g { position: absolute; }
  .pr-ol-sel { filter: url(#ol-sel); } .pr-ol-inst { filter: url(#ol-inst); } .pr-ol-hov { filter: url(#ol-hov); }
  .pr-house-kit { filter: sepia(.9) saturate(.55) brightness(.78); }
  .pr-house-kit.pr-ol-hov { filter: sepia(.9) saturate(.55) brightness(.78) url(#ol-hov); }
  .pr-shadow { position: absolute; border-radius: 50%; background: radial-gradient(closest-side, rgba(0,0,0,.42), rgba(0,0,0,0)); }
  .pr-patch { position: absolute; border-radius: 50%; background: radial-gradient(closest-side, rgba(255,255,255,.5), rgba(255,255,255,.28) 75%, rgba(255,255,255,.1)); border: 1px solid rgba(255,255,255,.85); box-sizing: border-box; }
  .pr-patch.is-target { background: radial-gradient(closest-side, rgba(255,252,240,.7), rgba(255,252,240,.3) 70%, rgba(255,252,240,.05)); border: 2px solid var(--lr-sel); }
  .pr-patch.is-here { border: 1px dashed var(--lr-sel); }
  .pr-tag { position: absolute; z-index: 6; transform: translateX(-50%); display: flex; align-items: center; gap: 5px; height: 18px; padding: 0 6px 0 5px; background: rgba(34,34,34,.9); border: 1px solid var(--lr-line); border-left: 3px solid var(--lr-id); border-radius: var(--lr-r); font-size: var(--lr-fs-s); font-weight: 600; color: var(--lr-text-1); white-space: nowrap; max-width: 120px; box-sizing: border-box; }
  .pr-tag > span { overflow: hidden; text-overflow: ellipsis; }
  .pr-tag .lr-dot { width: 6px; height: 6px; flex: none; }
  .pr-tag.is-float::after { content: ""; position: absolute; left: 50%; bottom: -5px; margin-left: -4px; border-left: 4px solid transparent; border-right: 4px solid transparent; border-top: 4px solid rgba(34,34,34,.9); }
  .pr-tag.is-selected { background: var(--lr-bg-5); outline: 1px solid var(--lr-sel); }
  .pr-tag.is-hover { background: var(--lr-bg-4); }
  .pr-tag.is-ghost { opacity: .45; }
  .pr-tag.is-drag { z-index: 9; transform: none; max-width: none; background: var(--lr-bg-3); box-shadow: 0 6px 16px rgba(0,0,0,.55); }
  .pr-tag.is-drag em { font-style: normal; font-weight: 400; color: var(--lr-text-2); margin-left: 4px; }
  .pr-offer { position: absolute; z-index: 6; transform: translateX(-50%); display: flex; align-items: center; gap: 5px; height: 20px; padding: 0 8px 0 6px; background: rgba(42,42,42,.92); border: 1px solid var(--lr-line-soft); border-radius: var(--lr-r); font-size: var(--lr-fs-s); color: var(--lr-text-1); white-space: nowrap; }
  .pr-notice { position: absolute; left: 50%; top: 10px; transform: translateX(-50%); z-index: 7; display: flex; align-items: center; gap: 6px; padding: 4px 10px; background: rgba(18,18,18,.88); border: 1px solid var(--lr-line-soft); border-radius: var(--lr-r-l); color: var(--lr-warn); font-size: var(--lr-fs-s); white-space: nowrap; }
  .pr-notice .lr-dot { width: 6px; height: 6px; }
  .pr-ph { position: absolute; right: 8px; top: 6px; z-index: 7; font-size: 11px; color: rgba(20,20,20,.55); }

  /* The band strip */
  .pr-strip { position: relative; flex: none; display: flex; align-items: flex-start; gap: 8px; padding: 4px 8px; background: var(--lr-bg-1); border-top: 1px solid var(--lr-line); overflow: hidden; box-sizing: border-box; }
  .pr-strip .st-marker { position: relative; flex: none; box-shadow: none; }
  .pr-div { flex: none; align-self: stretch; width: 1px; background: var(--lr-line-soft); margin: 0 -2px; }
  .pr-more { position: absolute; top: 0; bottom: 0; z-index: 3; width: 44px; display: flex; align-items: center; justify-content: flex-end; padding-right: 6px; gap: 4px; box-sizing: border-box;
             background: linear-gradient(to right, rgba(26,26,26,0), var(--lr-bg-1) 40%); font-size: var(--lr-fs-s); color: var(--lr-text-1); }
  .pr-more--r { right: 0; }
  .pr-more--l { left: 0; justify-content: flex-start; padding: 0 0 0 6px; background: linear-gradient(to left, rgba(26,26,26,0), var(--lr-bg-1) 40%); }
  .pr-more b { display: inline-flex; align-items: center; gap: 4px; height: 20px; padding: 0 5px; background: var(--lr-bg-4); border: 1px solid var(--lr-line-ctl); border-radius: var(--lr-r); font-weight: 500; }
  .pr-more .lr-dot { width: 6px; height: 6px; }
  .pr-nir { display: flex; align-items: center; height: 19px; padding: 0 8px; border-bottom: 1px solid var(--lr-line-soft); font-size: var(--lr-fs-s); color: var(--lr-text-3); white-space: nowrap; }
  .st-warnline.is-mute { color: var(--lr-mute); text-decoration: underline; text-underline-offset: 2px; }
  .pr-empty { display: flex; flex-direction: column; gap: 6px; padding: 8px 6px; }
  .pr-empty__title { font-size: var(--lr-fs-l); font-weight: 600; color: var(--lr-text-1); }
  .pr-empty__row { display: flex; align-items: center; gap: 10px; font-size: var(--lr-fs-s); color: var(--lr-text-2); }

  /* Player settings additions */
  .pr-x { margin-left: auto; width: 20px; height: 20px; display: inline-flex; align-items: center; justify-content: center; color: var(--lr-text-3); font-size: 15px; }
  .pr-ps-head { display: flex; align-items: center; }
  .pr-note { padding: 0 8px 4px 78px; font-size: var(--lr-fs-s); color: var(--lr-text-3); line-height: 1.35; }
  .pr-menu { position: absolute; z-index: 30; width: 268px; }
  .pr-menu .lr-menu__item .r { margin-left: auto; padding-left: 16px; color: var(--lr-text-3); font-size: var(--lr-fs-s); }
  .pr-menu .lr-menu__item.is-disabled .r { color: var(--lr-text-off); }

  /* Details row */
  .pr-details { width: 1440px; margin: 10px auto 0; display: flex; gap: 16px; align-items: flex-start; }
  .pr-card { background: var(--lr-bg-2); border: 1px solid var(--lr-line); border-radius: var(--lr-r-l); box-shadow: 0 10px 30px rgba(0,0,0,.55); overflow: hidden; }
  .pr-card__title { height: 26px; display: flex; align-items: center; justify-content: center; background: var(--lr-bg-3); border-bottom: 1px solid var(--lr-line); font-size: var(--lr-fs-l); font-weight: 500; color: var(--lr-text-1); }
  .pr-standline { padding: 8px 14px; border-bottom: 1px solid var(--lr-line-soft); font-size: var(--lr-fs-m); color: var(--lr-text-2); line-height: 1.4; }
  .pr-standline b { color: var(--lr-text-1); font-weight: 600; }
  .pr-standline .k { display: block; font-size: 11px; color: var(--lr-text-3); margin-bottom: 2px; }
  .pr-cred { padding: 10px 14px; font-size: var(--lr-fs-s); color: var(--lr-text-2); line-height: 1.45; }
  .pr-cred h4 { margin: 10px 0 4px; font-size: var(--lr-fs-s); font-weight: 600; color: var(--lr-text-1); }
  .pr-cred .row { padding: 5px 0; border-bottom: 1px solid var(--lr-line-soft); }
  .pr-cred .row b { color: var(--lr-text-1); font-weight: 500; }
  .pr-cred a { color: var(--lr-sel); text-decoration: underline; text-underline-offset: 2px; }
  .pr-cred .dim { color: var(--lr-text-3); }
'''


def _olf(fid, colour, op, r):
    return (f'<filter id="{fid}" x="-10%" y="-10%" width="120%" height="120%"><feComponentTransfer in="SourceAlpha" result="a"><feFuncA type="discrete" tableValues="0 0 1 1"/></feComponentTransfer>'
            f'<feMorphology in="a" operator="dilate" radius="{r}" result="d"/><feComposite in="d" in2="a" operator="out" result="ring"/>'
            f'<feFlood flood-color="{colour}" flood-opacity="{op}"/><feComposite in2="ring" operator="in" result="c"/>'
            f'<feMerge><feMergeNode in="SourceGraphic"/><feMergeNode in="c"/></feMerge></filter>')

OUTLINES = ('<svg width="0" height="0" style="position:absolute"><defs>' + _olf("ol-sel", "#62c8e8", .55, 1) + _olf("ol-inst", "#62c8e8", 1, 2)
            + _olf("ol-hov", "#b4b4b4", .9, 1) + '</defs></svg>')

# ---------------------------------------------------------------- places (room brief 4.3) and the placeholder fit
PLATE_W, PLATE_H = 2560, 1280
SAFE = (0.12 * PLATE_W, 0.10 * PLATE_H, 0.76 * PLATE_W, 0.82 * PLATE_H)   # placeholder safe frame in plate px

def proj(X, Y):
    """Brief floor point (m) to placeholder plate px. A rough fit to the proof plate, squeezed sideways."""
    k = 0.63 + max(0.0, (Y - 3.7)) / 9.85 * 0.30          # squeezed more near the camera than at the back wall
    u = 0.5 + 1.267 * k * X / (Y + 4)
    v = 0.221 + 3.946 / (Y + 4)
    return u * PLATE_W, v * PLATE_H

def ppm(Y):
    """Plate px per metre of height at depth Y (rough)."""
    return 1.25 / (Y + 4) * PLATE_H

# kind, name, spots {role: (X, Y)}, tag anchor (X, Y)
PLACES = {
    "d1": ("drum", "Drum riser", {"kit": (0.40, 10.30), "mic": (-1.35, 10.30)}, (0.40, 9.05)),
    "d2": ("drum", "Second kit", {"kit": (-3.45, 10.50), "mic": (-2.00, 8.90)}, (-3.45, 9.20)),
    "k1": ("keys", "Right keys", {"keys": (0.90, 7.70), "mic": (0.90, 6.75)}, (0.90, 6.35)),
    "k2": ("keys", "Left keys", {"keys": (-1.00, 7.90), "mic": (-1.00, 6.95)}, (-1.00, 6.55)),
    "s1": ("strung", "Left wall", {"amp": (-3.40, 8.50), "A": (-4.45, 7.80), "B": (-2.35, 7.80), "mic": (-3.40, 7.25)}, (-3.40, 6.85)),
    "s2": ("strung", "Right wall", {"amp": (3.40, 8.60), "A": (2.35, 7.90), "B": (4.45, 7.90), "mic": (3.40, 7.35)}, (3.40, 6.95)),
    "s3": ("strung", "Front left", {"amp": (-2.40, 4.40), "A": (-3.45, 3.70), "B": (-1.35, 3.70), "mic": (-2.40, 3.15)}, (-2.40, 2.75)),
    "s4": ("strung", "Front right", {"amp": (2.50, 4.60), "A": (1.45, 3.90), "B": (3.55, 3.90), "mic": (2.50, 3.35)}, (2.50, 2.95)),
    "s5": ("strung", "Front middle", {"amp": (0.00, 5.75), "A": (-1.05, 5.05), "B": (1.05, 5.05), "mic": (0.00, 4.50)}, (0.00, 4.15)),
    "s6": ("strung", "Beside the drums", {"amp": (3.40, 11.60), "A": (2.35, 10.90), "B": (4.45, 10.90), "mic": (3.40, 10.35)}, (3.40, 9.95)),
    "v1": ("singer", "Front mic 2", {"mic": (-0.45, 3.50)}, (-0.45, 3.10)),
    "v2": ("singer", "Front mic 3", {"mic": (0.55, 3.30)}, (0.55, 2.90)),
    "v3": ("singer", "Front mic 1", {"mic": (-1.00, 2.20)}, (-1.00, 1.80)),
    "v4": ("singer", "Vocal booth", {"mic": (2.75, 13.20)}, (2.75, 12.90)),
}
# tag anchors: on the floor 0.2 m in front of the place's front-most spot (the riser's front edge for the Drum riser)
for _pid, (_k, _n, _sp, _t) in list(PLACES.items()):
    if _pid == "d1":
        PLACES[_pid] = (_k, _n, _sp, (0.40, 9.40))
    elif _pid != "v4":
        PLACES[_pid] = (_k, _n, _sp, (_t[0], min(y for _, y in _sp.values()) - 0.2))
# Back places whose floor in front is hidden by nearer gear (with the brief's camera too: s4's amp hides s2's floor, k1's keys
# the riser's front, s1's amp the second kit's, s2's amp the floor before s6): their tags stand just above their gear (P2).
PLACES["d1"] = PLACES["d1"][:3] + ((0.40, 10.30, 1.45),)
PLACES["d2"] = PLACES["d2"][:3] + ((-3.45, 10.50, 1.45),)
PLACES["s6"] = PLACES["s6"][:3] + ((3.40, 11.60, 1.05),)
PLACES["s2"] = PLACES["s2"][:3] + ((3.40, 8.60, 1.05),)
KIND_WORDS = {"drum": "drummer", "keys": "keyboard player", "strung": "guitarist or bassist", "singer": "singer"}

# sprite: (file, real height m, w/h aspect)
SPR = {
    "strat": ("guitar_strat.png", 1.10, 468 / 988), "lespaul": ("guitar_lespaul.png", 1.10, 468 / 988),
    "es335": ("guitar_es335.png", 1.10, 468 / 988), "acoustic": ("guitar_acoustic.png", 1.10, 468 / 988),
    "pbass": ("bass_pbass.png", 1.20, 468 / 1092), "pjbass": ("bass_pjbass.png", 1.20, 468 / 1092),
    "toneking": ("toneking_cream.png", 0.66, 520 / 650), "toneking_red": ("toneking_red.png", 0.66, 520 / 650),
    "darkglass": ("darkglass_cab_8x10.png", 1.30, 572 / 1040), "nolly": ("nolly_cab_rhythm.png", 0.80, 572 / 650),
    "kit": ("drums_blue.png", 1.55, 1664 / 1300), "keys": ("keys.png", 1.0, 1040 / 832), "mic": ("vocals.png", 1.70, 676 / 1196),
}


class Inst:
    def __init__(self, name, live=True, fixed=False, lvl=-14, peak=-8, clip=False, muted=False, rec=False, warn="", bad=False,
                 grey=False, mute_line=False, sel=False):
        self.__dict__.update(locals())


class Pl:
    def __init__(self, name, idc, place, gear, insts, hears=True, sel=False, hover=False, sel_items=()):
        """place: station id or '' (not in the room). gear: {role: sprite key}. sel_items: roles outlined as the selected instrument."""
        self.__dict__.update(locals())

    def warn_level(self):
        if any(i.bad for i in self.insts):
            return "bad"
        if (not self.hears) or any(i.warn and not i.grey for i in self.insts):
            return "warn"
        return ""


def fit(area_w, area_h):
    """The safe-frame rule of P1, applied to the placeholder's safe frame."""
    sx, sy, sw, sh = SAFE
    s = min(area_w / sw, area_h / sh)
    left = (area_w - sw * s) / 2 - sx * s
    spare = area_h - sh * s
    top = spare * 0.6 - sy * s
    return s, left, top


BBOX = {"guitar_strat.png": [468, 988, 91, 124, 376, 753], "guitar_acoustic.png": [468, 988, 91, 102, 376, 753], "bass_pbass.png": [468, 1092, 91, 124, 376, 845],
        "bass_pjbass.png": [468, 1092, 91, 124, 376, 845], "toneking_cream.png": [520, 650, 25, 148, 415, 461], "darkglass_cab_8x10.png": [572, 1040, 113, 160, 458, 824],
        "nolly_cab_rhythm.png": [572, 650, 92, 148, 479, 445], "drums_blue.png": [1664, 1300, 192, 291, 1409, 1023], "keys.png": [1040, 832, 177, 241, 862, 638],
        "vocals.png": [676, 1196, 231, 154, 444, 986], "guitar_es335.png": [468, 988, 91, 92, 376, 753], "guitar_lespaul.png": [468, 988, 91, 118, 376, 753],
        "toneking_red.png": [520, 650, 25, 148, 415, 461]}   # sprite size and its opaque box (alpha > 200), measured in the browser


def gear_html(key, X, Y, s, ox, oy, cls=""):
    """Draws a sprite so its opaque part is the item's real height and its bottom stands on the floor point."""
    f, hm, _ = SPR[key]
    W, H, l, t, r, b = BBOX[f]
    px, py = proj(X, Y)
    k = hm * ppm(Y) * s / (b - t)          # screen px per sprite px
    w, h = W * k, H * k
    x = px * s + ox - ((l + r) / 2) * k
    y = py * s + oy - b * k
    return Y, f'<img src="../../Assets/{f}" alt="" class="{cls}" style="left:{x:.0f}px;top:{y:.0f}px;width:{w:.0f}px;height:{h:.0f}px">'


def house_html(kind, role, X, Y, s, ox, oy, cls=""):
    """House gear: plain black shapes standing in for the art's house items (P4)."""
    px, py = proj(X, Y)
    k = ppm(Y) * s
    x0, y0 = px * s + ox, py * s + oy
    if role == "kit":
        if kind == "d1":
            return gear_html("kit", X, Y, s, ox, oy, "pr-house-kit " + cls)
        # second kit: a throne only (its overheads are room dressing)
        w, h = .5 * k, .6 * k
        svg = (f'<svg class="pr-g {cls}" style="left:{x0 - w / 2:.0f}px;top:{y0 - h:.0f}px" width="{w:.0f}" height="{h:.0f}" viewBox="0 0 50 60">'
               f'<ellipse cx="25" cy="10" rx="18" ry="6" fill="#1b1b1b"/><rect x="23" y="12" width="4" height="34" fill="#333"/>'
               f'<path d="M25 44 L8 58 M25 44 L42 58 M25 44 L25 59" stroke="#2a2a2a" stroke-width="3"/></svg>')
        return Y, svg
    if role == "amp":
        w, h = .55 * k, .48 * k
        svg = (f'<svg class="pr-g {cls}" style="left:{x0 - w / 2:.0f}px;top:{y0 - h:.0f}px" width="{w:.0f}" height="{h:.0f}" viewBox="0 0 55 48">'
               f'<rect x="1" y="1" width="53" height="46" rx="3" fill="#161616" stroke="#2c2c2c"/><rect x="5" y="5" width="45" height="7" fill="#232323"/>'
               f'<rect x="5" y="14" width="45" height="29" fill="#0f0f0f"/><path d="M5 18h45M5 23h45M5 28h45M5 33h45M5 38h45" stroke="#1d1d1d"/></svg>')
        sh = f'<i class="pr-shadow" style="left:{x0 - w * .6:.0f}px;top:{y0 - 4:.0f}px;width:{w * 1.2:.0f}px;height:{max(6, h * .2):.0f}px"></i>'
        return Y, sh + svg
    if role == "keys":
        w, h = 1.2 * k, .8 * k
        svg = (f'<svg class="pr-g {cls}" style="left:{x0 - w / 2:.0f}px;top:{y0 - h:.0f}px" width="{w:.0f}" height="{h:.0f}" viewBox="0 0 120 80">'
               f'<path d="M20 30 L60 78 M60 30 L20 78 M60 30 L100 78 M100 30 L60 78" stroke="#1c1c1c" stroke-width="4"/>'
               f'<rect x="14" y="27" width="92" height="5" fill="#262626"/><rect x="88" y="50" width="22" height="5" rx="2" fill="#202020"/>'
               f'<path d="M92 55 L90 78 M106 55 L108 78" stroke="#262626" stroke-width="3"/></svg>')
        return Y, svg
    if role == "mic":
        w, h = .4 * k, 1.5 * k
        svg = (f'<svg class="pr-g {cls}" style="left:{x0 - w / 2:.0f}px;top:{y0 - h:.0f}px" width="{w:.0f}" height="{h:.0f}" viewBox="0 0 40 150">'
               f'<rect x="19" y="4" width="2.5" height="128" fill="#1e1e1e"/><rect x="17" y="2" width="6" height="30" rx="2" fill="#262626"/>'
               f'<path d="M20 130 L4 148 M20 130 L36 148 M20 130 L20 149" stroke="#222" stroke-width="3"/></svg>')
        return Y, svg
    return Y, ""


def roles_for(kind):
    return {"drum": ["kit", "mic"], "keys": ["keys", "mic"], "strung": ["amp", "A", "B", "mic"], "singer": ["mic"]}[kind]


def tag_pos(pid, s, ox, oy):
    t = PLACES[pid][3]
    X, Y, z = (t + (0.0,))[:3]
    px, py = proj(X, Y)
    return px * s + ox, py * s + oy - z * ppm(Y) * s - (2 if z else 0)


def patch_html(pid, s, ox, oy, cls=""):
    kind, _, spots, _ = PLACES[pid]
    xs = [proj(*p)[0] for p in spots.values()]
    ys = [p[1] for p in spots.values()]
    Ym = sum(ys) / len(ys)
    cx = (min(xs) + max(xs)) / 2 * s + ox
    w = max((max(xs) - min(xs)) * s * 1.0, 0.9 * ppm(Ym) * s)
    cy = proj(0, Ym)[1] * s + oy
    h = w * .32
    return f'<i class="pr-patch {cls}" style="left:{cx - w / 2:.0f}px;top:{cy - h / 2:.0f}px;width:{w:.0f}px;height:{h:.0f}px"></i>'


def room(players, area_w, area_h, *, hover_free="", patches=(), target="", here="", drag=None, notice="", empty=False):
    s, ox, oy = fit(area_w, area_h)
    pw, ph = PLATE_W * s, PLATE_H * s
    parts = [f'<div class="pr-plate" style="left:{ox:.0f}px;top:{oy:.0f}px;width:{pw:.0f}px;height:{ph:.0f}px"></div>']
    # fades where the placeholder's margin runs out (P1 rule 3)
    if oy > 0:
        parts.append(f'<i class="pr-fade" style="left:0;right:0;top:{oy:.0f}px;height:64px;background:linear-gradient(var(--lr-bg-0),rgba(18,18,18,0))"></i>')
    if oy + ph < area_h:
        parts.append(f'<i class="pr-fade" style="left:0;right:0;top:{oy + ph - 64:.0f}px;height:64px;background:linear-gradient(rgba(18,18,18,0),var(--lr-bg-0))"></i>')
    if ox > 0:
        parts.append(f'<i class="pr-fade" style="top:0;bottom:0;left:{ox:.0f}px;width:64px;background:linear-gradient(to right,var(--lr-bg-0),rgba(18,18,18,0))"></i>')
        parts.append(f'<i class="pr-fade" style="top:0;bottom:0;left:{ox + pw - 64:.0f}px;width:64px;background:linear-gradient(to left,var(--lr-bg-0),rgba(18,18,18,0))"></i>')
    if hover_free:
        parts.append(patch_html(hover_free, s, ox, oy))
    for pid in patches:
        parts.append(patch_html(pid, s, ox, oy, "is-target" if pid == target else ("is-here" if pid == here else "")))
    by_place = {p.place: p for p in players if p.place}
    items = []
    for pid, (kind, name, spots, _) in PLACES.items():
        p = by_place.get(pid)
        for role in roles_for(kind):
            X, Y = spots[role]
            key = p.gear.get(role) if p else None
            if key:
                cls = ("pr-ol-inst" if role in p.sel_items else "pr-ol-sel") if p.sel else ("pr-ol-hov" if p.hover else "")
                items.append(gear_html(key, X, Y, s, ox, oy, cls))
            else:
                if role in ("A", "B"):
                    continue          # no house stands: a stand comes with a player's guitar
                if role == "mic":
                    continue          # no house microphone stands: the place's cue-mixer stand (in the room picture) marks it
                hc = "pr-ol-hov" if hover_free == pid else ""
                items.append(house_html(pid if kind == "drum" else kind, role, X, Y, s, ox, oy, hc))
    items.sort(key=lambda t: -t[0])
    parts += [h for _, h in items]
    # tags, nearest last
    tags = []
    for pid, (kind, name, spots, tag) in sorted(PLACES.items(), key=lambda kv: -kv[1][3][1]):
        p = by_place.get(pid)
        tx, ty = tag_pos(pid, s, ox, oy)
        if p:
            wl = p.warn_level()
            dot = f'<i class="lr-dot lr-dot--{"bad" if wl == "bad" else "warn"}"></i>' if wl else ""
            cls = " is-selected" if p.sel else (" is-hover" if p.hover else "")
            if drag and drag[0] is p:
                cls += " is-ghost"
            if len(PLACES[pid][3]) > 2:
                cls += " is-float"
            tags.append(f'<div class="pr-tag{cls}" style="--lr-id:{ID[p.idc]};left:{tx:.0f}px;top:{ty:.0f}px"><span>{p.name}</span>{dot}</div>')
        elif hover_free == pid:
            tags.append(f'<div class="pr-offer" style="left:{tx:.0f}px;top:{ty:.0f}px"><svg width="12" height="12"><use href="#i-plus"/></svg>Add a {KIND_WORDS[kind]} here</div>')
    parts += tags
    if drag:
        p, x, y, words = drag
        parts.append(f'<div class="pr-tag is-drag" style="--lr-id:{ID[p.idc]};left:{x}px;top:{y}px"><span>{p.name}</span><em>{words}</em></div>'
                     f'<svg class="pr-g" style="left:{x - 14}px;top:{y - 12}px;z-index:10" width="14" height="18" viewBox="0 0 14 18"><path d="M1 1 L1 15 L4.5 11.5 L7 17 L9.5 16 L7 10.5 L12 10.5 Z" fill="#fff" stroke="#000"/></svg>')
    if notice:
        parts.append(f'<div class="pr-notice"><i class="lr-dot lr-dot--warn"></i>{notice}</div>')
    parts.append('<div class="pr-ph">Placeholder picture: the phase 0 proof room, today&rsquo;s camera</div>')
    return f'<div class="pr-room">{"".join(parts)}</div>'


def entry_html(p, w):
    sel = " is-selected" if p.sel else ""
    hov = " is-hover" if p.hover and not p.sel else ""
    h = [f'<div class="st-marker st-m2{sel}{hov}" style="--lr-id:{ID[p.idc]};width:{w}px">']
    h.append(f'<div class="st-marker__head"><span class="st-marker__name">{p.name}</span><span class="lr-grow"></span>'
             f'<span class="st-mixlink">{HEADPHONES}Mix</span></div>')
    if not p.hears:
        h.append('<div class="st-warnline st-warnline--head"><i class="lr-dot lr-dot--warn"></i>No headphones chosen</div>')
    if not p.place:
        h.append('<div class="pr-nir">Not in the room</div>')
    for i in p.insts:
        cls = "st-inst" + (" is-recording" if i.rec else "") + (" is-standby" if not i.live and not i.fixed else "") + (" is-selected" if i.sel else "") + (" is-muted" if i.muted else "")
        live = '<i class="st-live is-fixed"></i>' if i.fixed else f'<i class="st-live{" is-on" if i.live else ""}"></i>'
        r = '<span class="lr-lb lr-lb--rec is-on">R</span>' if i.rec else ""
        mdis = " is-disabled" if (not i.live and not i.fixed) else ""
        m = f'<span class="lr-lb lr-lb--mute{" is-on" if i.muted else ""}{mdis}">M</span>'
        h.append(f'<div class="{cls}"><div class="lr-strip lr-strip--row{" is-muted" if i.muted else ""}">{live}<div class="lr-plate"><span class="lr-plate__name">{i.name}</span></div>'
                 f'<span class="lr-lbs">{r}{m}</span>{hmeter(i.lvl, i.peak, i.clip, not i.live and not i.fixed)}</div>')
        if i.mute_line:
            h.append('<div class="st-warnline is-mute">Muted in your mix</div>')
        elif i.warn:
            dot = "lr-dot--bad" if i.bad else ("" if i.grey else "lr-dot--warn")
            col = " is-bad" if i.bad else (" is-grey" if i.grey else "")
            h.append(f'<div class="st-warnline{col}"><i class="lr-dot {dot}"></i>{i.warn}</div>')
        h.append('</div>')
    h.append('</div>')
    return "".join(h)


def ent_h(p):
    return HEAD + 2 + (0 if p.hears else 19) + (0 if p.place else 19) + sum(ROW + (LINE if (i.warn or i.mute_line) else 0) for i in p.insts)


def strip(players, col_w, *, scroll_left=0):
    """P3: one row, place order, not-in-the-room last; 168 to 240 px; scrolls when full."""
    inroom = [p for p in players if p.place]
    order = sorted(inroom, key=lambda p: (tag_x(p.place), -PLACES[p.place][3][1])) + [p for p in players if not p.place]
    n = len(order)
    L = col_w - 16
    w = int(max(168, min(240, (L - 8 * (n - 1)) / n)))
    k = max(1, int((L + 8) // (w + 8)))
    shown = order[scroll_left:scroll_left + k]
    hidden_r = order[scroll_left + k:]
    hidden_l = order[:scroll_left]
    tallest = max(ent_h(p) for p in players)
    height = tallest + LINE + 8           # one warning line kept in reserve
    parts = []
    for p in shown:
        if not p.place and (parts and 'pr-div' not in parts[-1]) and any(q.place for q in shown):
            parts.append('<i class="pr-div"></i>')
        parts.append(entry_html(p, w))
    more = ""
    if hidden_r:
        dot = '<i class="lr-dot lr-dot--warn"></i>' if any(q.warn_level() for q in hidden_r) else ""
        more += f'<div class="pr-more pr-more--r"><b>{len(hidden_r)}{dot} &rsaquo;</b></div>'
    if hidden_l:
        dot = '<i class="lr-dot lr-dot--warn"></i>' if any(q.warn_level() for q in hidden_l) else ""
        more += f'<div class="pr-more pr-more--l"><b>&lsaquo; {len(hidden_l)}{dot}</b></div>'
    return f'<div class="pr-strip" style="height:{height}px">{"".join(parts)}{more}</div>', height


def tag_x(pid):
    t = PLACES[pid][3]
    return proj(t[0], t[1])[0]


def toolbar(recording=False, tight=False, empty=False):
    dis = " is-disabled" if empty else ""
    addw = '<svg width="14" height="14"><use href="#i-plus"/></svg>' + ("" if tight else "Add player")
    scene = "No scenes" if empty else "2 &nbsp;Quiet 8856"
    nxt = "" if empty else ('Next' if tight else 'Next: 3 &nbsp;Harbour lights')
    rec = (f'<span class="lr-btn lr-btn--l lr-btn--rec is-on st-record"><svg width="12" height="12"><use href="#i-rec"/></svg>Recording take 4</span>' if recording else
           f'<span class="lr-btn lr-btn--l lr-btn--rec st-record{dis}"><svg width="12" height="12"><use href="#i-rec"/></svg>Record take</span>')
    beats = "" if tight else '<span class="st-beats"><i></i><i></i><i class="is-on"></i><i></i></span>'
    return f'''<div class="lr-bar">
<span class="lr-btn{" is-disabled" if recording else ""}">{addw}</span>
<span class="lr-sep"></span>
<span class="lr-btn lr-btn--icon{dis}"><svg width="14" height="14"><use href="#i-prev"/></svg></span><span class="lr-select" style="width:170px">{scene}</span>
<span class="lr-btn{dis}" style="gap:6px">{nxt}<svg width="12" height="12"><use href="#i-next"/></svg></span>
<span class="lr-sep"></span>
<span class="lr-btn lr-btn--icon is-on"><svg width="14" height="14"><use href="#i-click"/></svg></span><span class="lr-field lr-field--num" style="width:74px">120.0<span class="lr-field__unit">bpm</span></span><span class="lr-select" style="width:58px">4/4</span><span class="lr-btn">Tap</span>
{beats}
<span class="lr-grow"></span>
<span class="lr-bar__label">Song</span>
<span class="lr-select" style="width:{110 if tight else 150}px">Quiet 8856</span>
{rec}
</div>'''


def settings_html(p, inst, *, stands="", stands_note="", inst_note="", source="In 2", plugin="Tone King Imperial MKII", preset="Crunch 2",
                  amp_shown="Cream", kit=False, menu="", width=300):
    rows = []
    for i in p.insts:
        state = "live" if (i.live or i.fixed) else "standby"
        dot = '<i class="lr-dot lr-dot--warn"></i>' if (i.warn and not i.grey and not i.bad) else ('<i class="lr-dot lr-dot--bad"></i>' if i.bad else "")
        rows.append(f'<div class="st-list{" is-selected" if i.name == inst else ""}"><span style="width:12px;display:inline-flex">{dot}</span><span class="st-list__name">{i.name}</span><span class="lr-t3">{state}</span></div>')
    rows.append('<div class="st-list st-list--add"><svg width="12" height="12"><use href="#i-plus"/></svg>Add instrument or microphone</div>')
    kit_sec = ('<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Kit setup</div>'
               '<div class="lr-row"><label></label><span class="lr-btn">Drum pads...</span><span class="lr-btn">Hi-hat pedal...</span></div></div>') if kit else ""
    amp_row = f'<div class="lr-row"><label>Amp shown</label><span class="lr-select" style="flex:1">{amp_shown}</span></div>' if amp_shown else ""
    st_cls = ' style="flex:1;color:var(--lr-text-2)"' if not p.place else ' style="flex:1"'
    note = f'<div class="pr-note">{stands_note}</div>' if stands_note else ""
    inote = f'<div class="pr-note">{inst_note}</div>' if inst_note else ""
    return f'''<div class="lr-panel st-insp" style="--lr-id:{ID[p.idc]};position:relative;width:{width}px">
<div class="lr-panel__head pr-ps-head">Player settings<span class="pr-x">&times;</span></div>
<div class="st-insp__who"><span class="lr-field" style="flex:1;font-size:13px;font-weight:600">{p.name}</span></div>
<div class="lr-row" style="padding-top:4px"><label>Stands at</label><span class="lr-select"{st_cls}>{stands}</span></div>{note}
<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Instruments</div></div>
<div class="st-listwrap">{"".join(rows)}</div>
<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>{inst}</div>
<div class="lr-row"><label>Name</label><span class="lr-field" style="flex:1">{inst}</span></div>{inote}</div>
<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Input</div>
<div class="lr-row"><label>Source</label><span class="lr-select" style="flex:1">{source}</span></div></div>
{kit_sec}
<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Sound</div>
<div class="lr-row"><label>Plugin</label><span class="lr-select" style="flex:1"><span style="display:flex;align-items:center;gap:6px;overflow:hidden"><i class="lr-dot lr-dot--ok"></i>{plugin}</span></span></div>
<div class="lr-row"><label></label><span class="lr-t3" style="font-size:11px">{preset}</span></div>
{amp_row}</div>
<div class="st-foot"><span class="lr-btn">Save player</span><span class="lr-grow"></span><span class="lr-btn st-remove">Remove...</span></div>
{menu}
</div>'''


def helpline(name, text, acts=(), right="All changes saved", msg=""):
    a = "".join(f'<span class="lr-help__act">{k}<span>{v}</span></span>' for k, v in acts)
    m = f'<span>{msg}</span>' if msg else ""
    return (f'<div class="lr-help"><span class="lr-help__name">{name}</span><span>{text}</span>{a}'
            f'<span class="lr-help__right">{m}<span>{right}</span><span class="lr-key">?</span></span></div>')


CHROME = 24 + 36 + 32 + 22   # mac menu bar + shell + toolbar + help line (mockup screens include the menu bar)


def screen(caption, width, height, players, *, panel=None, panel_w=300, tight=False, recording=False, room_kw=None, empty_strip=None, hl="", overlay=""):
    col_w = width - (panel_w if panel else 0)
    if empty_strip:
        st, sh = empty_strip, 96
    else:
        st, sh = strip(players, col_w, **(room_kw.pop("strip_kw", {}) if room_kw else {}))
    area_h = height - CHROME - sh - 1
    rm = room(players, col_w, area_h, **(room_kw or {}))
    shell = SHELL_REC if recording else SHELL_IDLE
    return (f'<div class="mk-cap" style="width:{width}px">{caption}</div>'
            f'<div class="mk-screen" style="width:{width}px;height:{height}px">{MACBAR}<div class="mk-window">{shell}{toolbar(recording, tight, not players)}'
            f'<div class="mk-body"><div class="pr-col">{rm}{st}</div>{panel or ""}</div>{hl}</div>{overlay}</div>')


# ---------------------------------------------------------------- (a) a four-piece at 1440, a free place offered
def band4(rec=False):
    mason = Pl("Mason", "d", "d1", {"kit": "kit", "mic": "mic"},
               [Inst("Drums", lvl=-6, peak=-2, rec=rec), Inst("Vocal mic", fixed=True, lvl=-40, peak=-31, muted=True, rec=rec)])
    yash = Pl("Yash", "g", "s3", {"A": "strat", "B": "acoustic", "amp": "toneking", "mic": "mic"},
              [Inst("Vocals", fixed=True, lvl=-4, peak=0, clip=True, rec=rec), Inst("Electric", lvl=-10, peak=-6, rec=rec, sel=True), Inst("Acoustic", live=False)],
              sel=True, sel_items=("A", "amp"))
    john = Pl("John", "b", "s6", {"A": "pbass", "B": "lespaul", "amp": "darkglass"},
              [Inst("Bass", lvl=-12, peak=-7, rec=rec), Inst("Electric", live=False)], hears=False)
    ana = Pl("Ana", "v", "v1", {"mic": "mic"}, [Inst("Vocals", fixed=True, lvl=-9, peak=-4, mute_line=True)])
    return [mason, yash, john, ana]

pa = band4()
A = screen("<b>(a) A four-piece at 1440 x 900, Yash selected, the pointer on a free place.</b> The room is shown as rendered, undimmed, and fills the Stage above the band strip. "
           "Mason stands at the Drum riser, Yash at Front left, John Beside the drums, Ana at Front mic 2 (the first singer place by the brief&rsquo;s order; front mics are numbered left to right). "
           "Each has a <b>name tag</b> on the floor at their place; John&rsquo;s has an orange dot (no headphones chosen). Yash&rsquo;s gear is outlined from its masks, the live electric and its amp "
           "in 2 pt, the rest of his gear fainter; nothing else in the room changes. Free places keep the room&rsquo;s own plain gear (black combos, empty keys stands, a throne at the second kit). "
           "The pointer is on Front right: its house gear is outlined and the offer &ldquo;+ Add a guitarist or bassist here&rdquo; sits where a tag would. "
           "The band strip under the room carries each player&rsquo;s marker, in the order they stand, including Ana&rsquo;s &ldquo;Muted in your mix&rdquo;. "
           "Player settings gains <b>Stands at</b>.",
           1440, 900, pa,
           panel=settings_html(pa[1], "Electric", stands="Front left"),
           room_kw=dict(hover_free="s4"),
           hl=helpline("Front right", "Free guitar and bass place.", [("Click", "add a player here")]))

# ---------------------------------------------------------------- (b) eight players at 1240 x 760, the strip scrolling
def band8():
    g = Inst
    return [
        Pl("Mason", "d", "d1", {"kit": "kit", "mic": "mic"}, [g("Drums", lvl=-6, peak=-2), g("Vocal mic", fixed=True, lvl=-40, peak=-30)]),
        Pl("Yash", "g", "s3", {"A": "strat", "B": "acoustic", "amp": "toneking", "mic": "mic"},
           [g("Vocals", fixed=True), g("Electric", sel=True), g("Acoustic", live=False)], sel=True, sel_items=("A", "amp")),
        Pl("Lee", "g", "s4", {"A": "es335", "amp": "nolly"}, [g("Electric", lvl=-11, peak=-6)]),
        Pl("Priya", "k", "k1", {"keys": "keys", "mic": "mic"}, [g("Keys"), g("Vocals", fixed=True, lvl=-60, peak=-60, warn="No input chosen")]),
        Pl("Ana", "v", "v1", {"mic": "mic"}, [g("Vocals", fixed=True, lvl=-9)]),
        Pl("Kit", "d", "d2", {"kit": "kit"}, [g("Pads", warn="No drum kit chosen")]),
        Pl("John", "b", "s6", {"A": "pbass", "amp": "darkglass"}, [g("Bass")], hears=False),
        Pl("Sam", "b", "s2", {"A": "pjbass", "amp": "darkglass", "mic": "mic"}, [g("Bass"), g("Vocals", fixed=True)]),
    ]

pb = band8()
B = screen("<b>(b) Eight players at the smallest width, 1240 x 760, Player settings open at 300.</b> The room column is 940 wide: five entries of 180 at most fit, so the strip "
           "shows five at 180 and the button &ldquo;3 &rsaquo;&rdquo; says three more are to the right, with an orange dot because one of them (John) has a warning. "
           "Nothing inside an entry is removed; names would be cut before anything else. Every player still has a tag in the room, so names and warning dots of the "
           "scrolled-away entries stay in view (Kit&rsquo;s and John&rsquo;s dots). The safe frame keeps every place whole; at this shape a little ceiling and near floor show.",
           1240, 784, pb, panel=settings_html(pb[1], "Electric", stands="Front left"), tight=True,
           hl=helpline("3 more players", "One has a warning.", [("Click", "scroll"), ("&#8679;Scroll", "scroll")]))

# ---------------------------------------------------------------- (c) twelve players, two not in the room, Stands at open
def band12():
    g = Inst
    return [
        Pl("Mason", "d", "d1", {"kit": "kit", "mic": "mic"}, [g("Drums", lvl=-6, peak=-2, rec=True), g("Vocal mic", fixed=True, lvl=-40, peak=-30, rec=True)]),
        Pl("Kit", "d", "d2", {"kit": "kit"}, [g("Pads", rec=True)]),
        Pl("Priya", "k", "k1", {"keys": "keys"}, [g("Keys", rec=True)]),
        Pl("Yash", "g", "s3", {"A": "strat", "amp": "toneking", "mic": "mic"}, [g("Vocals", fixed=True, rec=True), g("Electric", rec=True)]),
        Pl("Lee", "g", "s4", {"A": "es335", "amp": "nolly"}, [g("Electric", rec=True)], hover=True),
        Pl("Rui", "g", "s5", {"A": "lespaul", "amp": "toneking_red"}, [g("Electric", rec=True)]),
        Pl("Ana", "g", "s1", {"A": "acoustic", "mic": "mic"}, [g("Acoustic", rec=True), g("Vocals", fixed=True, rec=True)]),
        Pl("John", "b", "s6", {"A": "pbass", "amp": "darkglass"}, [g("Bass", rec=True)]),
        Pl("Sam", "b", "s2", {"A": "pjbass", "amp": "darkglass"}, [g("Bass", rec=True)]),
        Pl("Zoe", "v", "v1", {"mic": "mic"}, [g("Vocals", fixed=True, lvl=-60, peak=-60, warn="No input chosen: not being recorded")]),
        Pl("Ben", "g", "", {}, [g("Electric", rec=True, sel=True)], sel=True),
        Pl("Tom", "g", "", {}, [g("Electric", rec=True)]),
    ]

pc = band12()
menu_c = ('<div class="lr-menu pr-menu" style="left:1176px;top:178px;width:258px"><div class="lr-menu__title">Guitar and bass places</div>'
          '<div class="lr-menu__item">Front left<span class="r">Yash &middot; swap</span></div>'
          '<div class="lr-menu__item is-hl">Front right<span class="r">Lee &middot; swap</span></div>'
          '<div class="lr-menu__item">Left wall<span class="r">Ana &middot; swap</span></div>'
          '<div class="lr-menu__item">Right wall<span class="r">Sam &middot; swap</span></div>'
          '<div class="lr-menu__item">Front middle<span class="r">Rui &middot; swap</span></div>'
          '<div class="lr-menu__item">Beside the drums<span class="r">John &middot; swap</span></div>'
          '<div class="lr-menu__sep"></div><div class="lr-menu__item is-checked is-disabled">Not in the room</div>'
          '<div class="lr-menu__title" style="height:auto;padding:2px 12px 6px 22px;white-space:normal;line-height:1.35">Lee will then be not in the room. Lee still plays and records as normal.</div></div>')
C = screen("<b>(c) Twelve players at 1440 x 900, take 4 being recorded, Ben selected.</b> Two drummers, one keyboard player, eight guitarists and bassists and a singer. "
           "The six guitar and bass places are full, so Ben and Tom are <b>not in the room</b>: no gear, no tag, and their entries stand last in the strip, after a divider, "
           "with the grey line &ldquo;Not in the room&rdquo;. They play, hear and record as normal (R lit). Player settings: Stands at reads &ldquo;Not in the room&rdquo; "
           "with &ldquo;Every guitar and bass place is taken. Ben still plays, hears and records as normal.&rdquo; under it; its menu is open, offering a swap with each player at a guitar and bass place. The highlighted row, Front right, lights that place in the room as a drag would (floor patch, 2 pt edge) and outlines Lee&rsquo;s gear; the menu&rsquo;s note names him. "
           "Twelve tags, none touching. The free places (Left keys, two front mics, the booth) keep their house gear. "
           "&ldquo;Not being recorded&rdquo; stays at the top of the room for the length of the take.",
           1440, 900, pc,
           panel=settings_html(pc[10], "Electric", stands="Not in the room", stands_note="Every guitar and bass place is taken. Ben still plays, hears and records as normal.",
                               plugin="Archetype Nolly", preset="Rhythm", amp_shown="Matches the plugin"),
           overlay=menu_c,
           recording=True,
           room_kw=dict(notice="Not being recorded: Zoe&rsquo;s vocals (no input chosen).", strip_kw=dict(scroll_left=6), patches=("s4",), target="s4"),
           hl=helpline("Stands at", "Where Ben stands in the room. Only the picture: nothing about the sound changes.", [("Click", "choose a place, or swap with someone")],
                       right="Recording"))

# ---------------------------------------------------------------- (d) dragging John to swap
pd = band4()
pd[1].sel = False; pd[1].sel_items = (); pd[1].insts[1].sel = False; pd[1].hover = True
pd[2].sel = True; pd[2].sel_items = ("A", "amp"); pd[2].insts[0].sel = True
s_d, ox_d, oy_d = fit(1140, 900 - CHROME - (HEAD + 2 + 19 + 2 * ROW + LINE + 8 + 26 + 17) - 1)
tx, ty = tag_pos("s3", s_d, ox_d, oy_d)
D = screen("<b>(d) Moving a player by dragging (1440).</b> John&rsquo;s bass was pressed and moved: his gear stays where it is, outlined; a copy of his tag follows the pointer. "
           "Every place that would take him shows its floor patch: the free guitar and bass places, and Yash&rsquo;s (a swap). His own place has the outlined patch. "
           "The pointer is over Front left, so its patch is bright, Yash is outlined, and the tag reads &ldquo;&#8644; Swap with Yash&rdquo;. "
           "The Drum riser, keys places and front mics show nothing: they do not take a bassist. Drop to swap; Escape or a drop anywhere else changes nothing.",
           1440, 900, pd, panel=settings_html(pd[2], "Bass", stands="Beside the drums", plugin="Darkglass Ultra", preset="Grind", amp_shown="Matches the plugin"),
           room_kw=dict(patches=("s1", "s2", "s3", "s4", "s5", "s6"), target="s3", here="s6",
                        drag=(pd[2], int(tx) - 30, int(ty) - 90, "&#8644; Swap with Yash")),
           hl=helpline("Move John", "Drop on a lit place.", [("", "&#8644; Swap with Yash"), ("Esc", "cancel")]))

# ---------------------------------------------------------------- (e) the empty band
empty_strip = ('<div class="pr-strip" style="height:96px"><div class="pr-empty"><div class="pr-empty__title">No players yet</div>'
               '<div class="pr-empty__row">Add each person in the band. Then choose the input they plug into and the sound they play through.</div>'
               '<div class="pr-empty__row"><span class="lr-btn lr-btn--default">Add player</span><span class="lr-t3">or click a place in the room</span>'
               '<span style="margin-left:18px;color:var(--lr-warn)">Sound plays through: MacBook Air Speakers.</span><span class="lr-t3" style="text-decoration:underline">Change...</span></div></div></div>')
E = screen("<b>(e) The empty band, &ldquo;No players yet&rdquo; (1440).</b> The empty state moves from the middle of the room into the band strip, so the room shows whole: the house kit on the riser, "
           "the house combos, empty keys stands and the second kit&rsquo;s throne. The pointer is on the riser, which offers &ldquo;+ Add a drummer here&rdquo;. "
           "The engine line (sound on the Mac&rsquo;s speakers) stays with the empty state, as in today&rsquo;s app.",
           1440, 900, [], room_kw=dict(hover_free="d1"), empty_strip=empty_strip,
           hl=helpline("Drum riser", "Free drum place.", [("Click", "add a player here")]))

# ---------------------------------------------------------------- (f) details: Add player's line, Credits
F = '''<div class="mk-cap"><b>(f) Details.</b> Left: the line at the foot of the Add player sheet&rsquo;s right column, in its four cases (a reading, not a control; Stands at is the one home).
Right: the Credits window, from Live Room &gt; Credits... (titles and authors here are placeholders: the real list is generated into <code>Assets/stage/credits.json</code>).</div>
<div class="pr-details">
 <div class="pr-card" style="width:520px"><div class="pr-card__title">Add player: where they will stand</div>
  <div class="pr-standline"><span class="k">A free place by the order</span><b>Stands at:</b> Front left</div>
  <div class="pr-standline"><span class="k">Opened by clicking a free place that takes them</span><b>Stands at:</b> Beside the drums (the place you clicked)</div>
  <div class="pr-standline"><span class="k">Opened from a place that does not take them</span>Beside the drums is for a guitarist or bassist, so Ana stands at <b>Right keys</b>.</div>
  <div class="pr-standline" style="border-bottom:0"><span class="k">Every place of their kind is taken (grey, no dot; Add stays enabled)</span><b>Not in the room:</b> every guitar and bass place is taken. Ben still plays, hears and records as normal.</div>
 </div>
 <div class="pr-card" style="width:520px"><div class="pr-card__title">Credits</div>
  <div class="pr-cred">The room and its gear are built from these free models and pictures. Thank you to the people who made them.
   <h4>Instruments</h4>
   <div class="row"><b>Electric guitar, sunburst</b> &middot; &ldquo;Model title&rdquo; by Author name &middot; <a>CC BY 4.0</a> &middot; <a>Source</a></div>
   <div class="row"><b>Electric guitar, cherry</b> &middot; &ldquo;Model title&rdquo; by Author name &middot; <a>CC BY 4.0</a> &middot; <a>Source</a></div>
   <div class="row"><b>Drum kit, black</b> &middot; &ldquo;Model title&rdquo; by Author name &middot; <a>CC BY 4.0</a> &middot; Changed: black shells &middot; <a>Source</a></div>
   <div class="row"><b>Keyboard</b> &middot; &ldquo;Model title&rdquo; by Author name &middot; <a>CC BY 4.0</a> &middot; <a>Source</a></div>
   <h4>Room</h4>
   <div class="row"><b>Rugs</b> &middot; photographs from a museum&rsquo;s open-access collection &middot; <a>CC0</a></div>
   <p class="dim">Everything else in the room was made for Live Room.</p>
  </div>
 </div>
</div>'''

HTML = f"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Live Room: Stage mockups (photoreal Stage)</title>
<link rel="stylesheet" href="tokens.css">
<style>{CSS}{CSS2}</style>
</head>
<body class="lr">
{ICONS}
{OUTLINES}
<div class="mk-cap" style="font-size:15px;color:var(--lr-text-1);font-weight:600">Live Room &middot; Stage tab &middot; the photoreal Stage, revision P of 2026-12-08 (spec: Design/03-stage.md)</div>
<div class="mk-cap">The room picture is a placeholder (the phase 0 proof room with today&rsquo;s camera, not the room brief&rsquo;s); places are the brief&rsquo;s fourteen, fitted roughly onto it; gear is today&rsquo;s sprites and the room&rsquo;s own gear is drawn as plain shapes. Judge the layout, tags, strip, outlines and states, not the art.</div>
{A}
{B}
{C}
{D}
{E}
{F}
</body>
</html>
"""

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "stage.html")
with open(out, "w") as f:
    f.write(HTML)
print("wrote", os.path.normpath(out), len(HTML))
