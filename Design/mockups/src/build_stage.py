#!/usr/bin/env python3
"""Writes ../stage.html (static HTML, no script in the output). Run: python3 build_stage.py
Design source for the Stage tab mockups; the spec is Design/03-stage.md, as revised on 2026-12-07
(one home per setting: one Stage, status-only markers in a front lane, Player settings)."""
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


class Inst:
    def __init__(self, name, live=True, fixed=False, lvl=-14, peak=-8, clip=False, muted=False, rec=False, warn="", bad=False, sel=False, grey=False):
        self.__dict__.update(locals())


class Player:
    def __init__(self, name, idc, x, floor, gear, insts, hears=True, sel=False, hover=False):
        """x: centre of the gear in world px; floor: y of the gear's front edge in world px; gear: [(img, w, h, dx, standby)]"""
        self.__dict__.update(locals())

    def height(self):
        return HEAD + 2 + (0 if self.hears else LINE + 2) + sum(ROW + (LINE if i.warn else 0) for i in self.insts)


def marker_html(p, left, top, w):
    sel = " is-selected" if p.sel else ""
    link_cls = " is-warn" if not p.hears else ""
    h = [f'<div class="st-marker st-m2{sel}" style="--lr-id:{ID[p.idc]};left:{left}px;top:{top}px;width:{w}px">']
    h.append(f'<div class="st-marker__head"><span class="st-marker__name">{p.name}</span><span class="lr-grow"></span>'
             f'<span class="st-mixlink{link_cls}">{HEADPHONES}Mix</span></div>')
    if not p.hears:
        h.append('<div class="st-warnline st-warnline--head"><i class="lr-dot lr-dot--warn"></i>No headphones chosen</div>')
    for i in p.insts:
        cls = "st-inst" + (" is-recording" if i.rec else "") + (" is-standby" if not i.live and not i.fixed else "") + (" is-selected" if i.sel else "") + (" is-muted" if i.muted else "")
        live = '<i class="st-live is-fixed"></i>' if i.fixed else f'<i class="st-live{" is-on" if i.live else ""}"></i>'
        r = '<span class="lr-lb lr-lb--rec is-on">R</span>' if i.rec else ""
        mdis = " is-disabled" if (not i.live and not i.fixed) else ""
        m = f'<span class="lr-lb lr-lb--mute{" is-on" if i.muted else ""}{mdis}">M</span>'
        h.append(f'<div class="{cls}"><div class="lr-strip lr-strip--row{" is-muted" if i.muted else ""}">{live}<div class="lr-plate"><span class="lr-plate__name">{i.name}</span></div>'
                 f'<span class="lr-lbs">{r}{m}</span>{hmeter(i.lvl, i.peak, i.clip, not i.live and not i.fixed)}</div>')
        if i.warn:
            dot = "lr-dot--bad" if i.bad else ("" if i.grey else "lr-dot--warn")
            col = " is-bad" if i.bad else (" is-grey" if i.grey else "")
            h.append(f'<div class="st-warnline{col}"><i class="lr-dot {dot}"></i>{i.warn}</div>')
        h.append('</div>')
    h.append('</div>')
    return "".join(h)


def lanes(players, room_w, room_h):
    """The lane rule of Design/03-stage.md 4.3. Returns [(player, left, top, w)] and the lane top."""
    L = room_w - 16
    n = len(players)
    order = sorted(players, key=lambda p: p.x)
    def fits(k): return k * 168 + 8 * (k - 1) <= L
    rows = [order] if fits(n) else [order[0::2], order[1::2]]
    placed = []
    bottom = room_h - 8
    tops = []
    two = len(rows) == 2
    for li, lane in enumerate(reversed(rows)):          # the front lane is laid out first, at the bottom
        k = len(lane)
        w = int(max(168, min(240, (L - 8 * (k - 1)) / k)))
        hgt = max(p.height() for p in lane)
        top = bottom - hgt
        tops.append(top)
        xs = []
        for p in lane:
            x = max(p.cx - w / 2, (xs[-1] + w + 8) if xs else 8)
            xs.append(x)
        for j in range(k - 1, -1, -1):
            limit = (xs[j + 1] - 8 - w) if j < k - 1 else (8 + L - w)
            xs[j] = min(xs[j], limit)
        for p, x in zip(lane, xs):
            placed.append((p, int(x), top, w, two and li == 0))
        bottom = top - 8
    return placed, min(tops)


def room_html(players, room_w, room_h, notice=""):
    world_w, world_h = 1572, 786
    scale = max(room_h / world_h, room_w / world_w)
    ww, wh = world_w * scale, world_h * scale
    tx, ty = (room_w - ww) / 2, room_h - wh
    for p in players:
        p.cx = p.x * scale + tx
    placed, lane_top = lanes(players, room_w, room_h)
    limit = lane_top - 12          # gear is drawn no lower than this (room px)
    gear = []
    lines = []
    for p in players:
        fy = min(p.floor * scale + ty, limit)
        for (img, w, h, dx, standby) in p.gear:
            w2, h2 = w * scale, h * scale
            left = (p.x + dx) * scale + tx - w2 / 2
            gear.append(f'<i class="st-shadow" style="left:{left:.0f}px;top:{fy - 14:.0f}px;width:{w2:.0f}px"></i>'
                        f'<img src="../../Assets/{img}" alt="" class="{"is-standby" if standby else ""}" style="left:{left:.0f}px;top:{fy - h2:.0f}px;width:{w2:.0f}px;height:{h2:.0f}px">')
        if p.sel or p.hover:
            gear.insert(0, f'<i class="st-ring{" st-ring--hover" if not p.sel else ""}" style="left:{p.cx - 120:.0f}px;top:{fy - 20:.0f}px;width:240px"></i>')
        p.fy = fy
    over = []
    for (p, left, top, w, lower) in placed:
        ex = min(max(p.cx, left + 12), left + w - 12)
        col = "var(--lr-sel)" if p.sel else ID[p.idc]
        op = 1 if (p.sel or getattr(p, 'hover', False)) else 0.6
        if lower:
            if p.sel or getattr(p, 'hover', False):
                over.append(f'<line x1="{p.cx:.0f}" y1="{p.fy + 2:.0f}" x2="{ex:.0f}" y2="{top}" stroke="{col}" stroke-opacity="1" stroke-width="1"/>')
            continue
        lines.append(f'<line x1="{p.cx:.0f}" y1="{p.fy + 2:.0f}" x2="{ex:.0f}" y2="{top}" stroke="{col}" stroke-opacity="{op}" stroke-width="1"/>')
    markers = "".join(marker_html(p, l, t, w) for (p, l, t, w, _) in placed)
    over_svg = f'<svg class="st-leaders" style="z-index:5" width="{room_w}" height="{room_h}">{"".join(over)}</svg>' if over else ""
    amps = AMPS
    note = f'<div class="st-notice"><i class="lr-dot lr-dot--warn"></i>{notice}</div>' if notice else ""
    return (f'<div class="st-room" style="width:{room_w}px;height:{room_h}px;flex:none"><div class="st-room__img2" style="left:{tx:.0f}px;top:{ty:.0f}px;width:{ww:.0f}px;height:{wh:.0f}px"></div>'
            + "".join(a(scale, tx, ty) for a in amps) + "".join(gear)
            + f'<div class="st-room__shade"></div><svg class="st-leaders" width="{room_w}" height="{room_h}">{"".join(lines)}</svg>{markers}{over_svg}{note}</div>')


def amp(img, x, bottom, w, h):
    return lambda s, tx, ty: (f'<img class="st-amp" src="../../Assets/{img}" alt="" style="left:{x * s + tx - w * s / 2:.0f}px;top:{bottom * s + ty - h * s:.0f}px;width:{w * s:.0f}px;height:{h * s:.0f}px">')


AMPS = [amp("toneking_cream.png", 470, 420, 140, 175), amp("darkglass_cab_8x10.png", 1110, 430, 130, 236)]


def toolbar(recording=False, take=4, tight=False, empty=False):
    dis = " is-disabled" if empty or recording else ""
    addw = '<svg width="14" height="14"><use href="#i-plus"/></svg>' + ("" if tight else "Add player")
    scene = "No scenes" if empty else "2 &nbsp;Quiet 8856"
    nxt = "" if empty else ('Next' if tight else 'Next: 3 &nbsp;Harbour lights')
    rec = (f'<span class="lr-btn lr-btn--l lr-btn--rec is-on st-record"><svg width="12" height="12"><use href="#i-rec"/></svg>Recording take {take}</span>' if recording else
           f'<span class="lr-btn lr-btn--l lr-btn--rec st-record{" is-disabled" if empty else ""}"><svg width="12" height="12"><use href="#i-rec"/></svg>Record take</span>')
    beats = "" if tight else '<span class="st-beats"><i></i><i></i><i class="is-on"></i><i></i></span>'
    return f'''<div class="lr-bar">
<span class="lr-btn{dis if recording else ""}">{addw}</span>
<span class="lr-sep"></span>
<span class="lr-btn lr-btn--icon{" is-disabled" if empty else ""}"><svg width="14" height="14"><use href="#i-prev"/></svg></span><span class="lr-select" style="width:170px">{scene}</span>
<span class="lr-btn{" is-disabled" if empty else ""}" style="gap:6px">{nxt}<svg width="12" height="12"><use href="#i-next"/></svg></span>
<span class="lr-sep"></span>
<span class="lr-btn lr-btn--icon is-on"><svg width="14" height="14"><use href="#i-click"/></svg></span><span class="lr-field lr-field--num" style="width:74px">120.0<span class="lr-field__unit">bpm</span></span><span class="lr-field" style="width:38px;justify-content:center">4/4</span><span class="lr-btn">Tap</span>
{beats}
<span class="lr-grow"></span>
{"" if tight else '<span class="lr-bar__label">Into</span>'}
<span class="lr-select" style="width:{110 if tight else 150}px">Quiet 8856</span>
{rec}
</div>'''


def settings_html(p, inst, *, source="In 2", source_warn=False, plugin="Tone King Imperial MKII", preset="Crunch 2", amp_shown="Cream", kit=False,
                  midi=False, menu=""):
    rows = []
    for i in p.insts:
        state = "live" if (i.live or i.fixed) else "standby"
        dot = '<i class="lr-dot lr-dot--warn"></i>' if (i.warn and not i.grey and not i.bad) else ('<i class="lr-dot lr-dot--bad"></i>' if i.bad else "")
        rows.append(f'<div class="st-list{" is-selected" if i.name == inst else ""}"><span class="st-list__name">{i.name}</span>{dot}<span class="lr-t3">{state}</span></div>')
    rows.append('<div class="st-list st-list--add"><svg width="12" height="12"><use href="#i-plus"/></svg>Add instrument or microphone</div>')
    kit_sec = ('<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Kit setup</div>'
               '<div class="lr-row"><label></label><span class="lr-btn">Drum pads...</span><span class="lr-btn">Hi-hat pedal...</span></div></div>') if kit else ""
    midi_row = '<div class="lr-row"><label></label><span class="lr-btn">MIDI monitor...</span></div>' if midi else ""
    amp_row = f'<div class="lr-row"><label>Amp shown</label><span class="lr-select" style="flex:1">{amp_shown}</span></div>' if amp_shown else ""
    src_cls = " st-warntext" if source_warn else ""
    return f'''<div class="lr-panel st-insp" style="--lr-id:{ID[p.idc]};position:relative">
<div class="lr-panel__head">Player settings</div>
<div class="st-insp__who"><span class="lr-field" style="flex:1;font-size:13px;font-weight:600">{p.name}</span></div>
<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Instruments</div></div>
<div class="st-listwrap">{"".join(rows)}</div>
<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>{inst}</div>
<div class="lr-row"><label>Name</label><span class="lr-field" style="flex:1">{inst}</span></div></div>
<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Input</div>
<div class="lr-row"><label>Source</label><span class="lr-select{src_cls}" style="flex:1">{source}</span></div>{midi_row}</div>
{kit_sec}
<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Sound</div>
<div class="lr-row"><label>Plugin</label><span class="lr-select" style="flex:1"><span style="display:flex;align-items:center;gap:6px;overflow:hidden"><i class="lr-dot lr-dot--ok"></i>{plugin}</span></span></div>
<div class="lr-row"><label></label><span class="lr-t3" style="font-size:11px">{preset}</span></div>
<div class="lr-row"><label></label><span class="lr-btn"><svg width="14" height="14"><use href="#i-window"/></svg>Open plugin window</span></div>
{amp_row}</div>
<div class="st-foot"><span class="lr-btn">Save player</span><span class="lr-grow"></span><span class="lr-btn st-remove">Remove...</span></div>
{menu}
</div>'''


def helpline(name, text, acts=(), right="All changes saved", msg=""):
    a = "".join(f'<span class="lr-help__act">{k}<span>{v}</span></span>' for k, v in acts)
    m = f'<span>{msg}</span>' if msg else ""
    return (f'<div class="lr-help"><span class="lr-help__name">{name}</span><span>{text}</span>{a}'
            f'<span class="lr-help__right">{m}<span>{right}</span><span class="lr-key">?</span></span></div>')


def screen(caption, tb, room, panel, hl, width=1440, recording=False):
    sh = SHELL_REC if recording else SHELL_IDLE
    return (f'<div class="mk-cap" style="width:{width}px">{caption}</div>'
            f'<div class="mk-screen" style="width:{width}px;height:900px">{MACBAR}<div class="mk-window">{sh}{tb}'
            f'<div class="mk-body">{room}{panel}</div>{hl}</div></div>')


# ---------------------------------------------------------------- the band
def band4(recording=False, sel="Yash"):
    R = recording
    yash = Player("Yash", "g", 430, 600, [("vocals.png", 150, 265, -95, False), ("guitar_strat.png", 112, 236, 25, False), ("guitar_acoustic.png", 110, 232, 115, True)],
                  [Inst("Vocals", fixed=True, lvl=-4, peak=0, clip=True, rec=R), Inst("Electric", lvl=-10, peak=-6, rec=R, sel=(sel == "Yash")), Inst("Acoustic", live=False)],
                  sel=(sel == "Yash"))
    mason = Player("Mason", "d", 790, 560, [("drums_blue.png", 390, 305, 0, False)],
                   [Inst("Drums", lvl=-6, peak=-2, rec=R and sel != "Mason", warn=("EFNOTE 5 not connected" if sel == "Mason" else ""), sel=(sel == "Mason")),
                    Inst("Vocal mic", fixed=True, lvl=-40, peak=-31, muted=True, rec=R)], sel=(sel == "Mason"))
    john = Player("John", "b", 1110, 610, [("bass_pbass.png", 112, 262, -50, False), ("guitar_lespaul.png", 110, 232, 60, True)],
                  [Inst("Bass", lvl=-12, peak=-7, rec=R), Inst("Electric", live=False)], hears=False)
    priya = Player("Priya", "k", 1300, 620, [("keys.png", 230, 184, 0, False), ("vocals.png", 140, 250, 150, False)],
                   [Inst("Keys", lvl=-16, peak=-10, rec=R),
                    Inst("Vocals", fixed=True, lvl=-60, peak=-60, warn=("No input chosen: not being recorded" if R else "No input chosen"))])
    return [yash, mason, john, priya]


# (a) recording, Yash selected
pa = band4(recording=True, sel="Yash")
room_a = room_html(pa, 1140, 786, notice="Not being recorded: Priya&rsquo;s vocals (no input chosen).")
panel_a = settings_html(pa[0], "Electric")
help_a = helpline("M", "Mute. Silences this instrument for everyone: the room and every player&rsquo;s headphones.", [("M", ""), ("&#8997;Click", "all")],
                  msg='<i class="lr-dot lr-dot--bad" style="display:inline-block;margin-right:5px"></i>Yash &middot; Vocals clipped at 01:07', right="Recording")
A = screen("<b>(a) One Stage, take 4 being recorded, Yash selected (1440).</b> No Perform / Edit switch. Markers stand in a lane along the front of the room, "
           "joined to their gear by thin lines, never overlapping each other or the gear. Each row: live light, name, R while recording, M, meter with clip light. "
           "No faders, no level numbers, no plugin line: a second line appears only for a problem (Priya&rsquo;s vocals, John&rsquo;s headphones). "
           "Player settings at the right shows only who Yash is and what he plays; levels are on the Mixes tab (the Mix link).",
           toolbar(recording=True), room_a, panel_a, help_a, recording=True)

# (b) Mason selected, his kit's device is away; the Source menu opened from his warning line
pb = band4(recording=False, sel="Mason")
menu_b = ('<div class="lr-menu st-srcmenu"><div class="lr-menu__title">MIDI device for Mason&rsquo;s drums</div>'
          '<div class="lr-menu__item">No MIDI device</div><div class="lr-menu__item">All MIDI devices</div><div class="lr-menu__sep"></div>'
          '<div class="lr-menu__item is-checked st-warntext">EFNOTE 5 (not connected)</div><div class="lr-menu__item is-hl">Roland TD-17</div>'
          '<div class="lr-menu__item">IAC Driver Bus 1</div></div>')
room_b = room_html(pb, 1140, 786)
panel_b = settings_html(pb[1], "Drums", source="EFNOTE 5 (not connected)", source_warn=True, plugin="Superior Drummer 3", preset="Kit: Death &amp; Darkness",
                        amp_shown="", kit=True, midi=True, menu=menu_b)
help_b = helpline("Input", "The MIDI device Mason&rsquo;s drums are played from.", [("Click", "choose")])
B = screen("<b>(b) A warning is a way to its one home (1440).</b> Mason clicked &ldquo;EFNOTE 5 not connected&rdquo; on his marker: his drums are selected and the Source menu "
           "opens from its row in Player settings, where it always lives. The marker has no menus of its own. Player settings for a kit: Input, Kit setup, Sound. "
           "No Level, no Output to mixes, no Hears through.",
           toolbar(), room_b, panel_b, help_b)

# (c) eight players at 1240: two lanes
def band8():
    def p(name, idc, x, floor, imgs, insts, **kw):
        return Player(name, idc, x, floor, imgs, insts, **kw)
    g = lambda img="guitar_strat.png", dx=0, sb=False: (img, 100, 210, dx, sb)
    v = lambda dx=0: ("vocals.png", 120, 220, dx, False)
    return [
        p("Yash", "g", 290, 520, [v(-55), g(dx=40)], [Inst("Vocals", fixed=True), Inst("Electric", sel=True)], sel=True),
        p("Ana", "v", 470, 470, [v()], [Inst("Vocals", fixed=True, lvl=-9)]),
        p("Lee", "g", 600, 530, [g("guitar_es335.png"), g("guitar_acoustic.png", 90, True)], [Inst("Electric"), Inst("Acoustic", live=False)]),
        p("Mason", "d", 790, 500, [("drums_blue.png", 340, 265, 0, False)], [Inst("Drums", lvl=-6, peak=-2), Inst("Vocal mic", fixed=True, lvl=-40, peak=-30)], hover=True),
        p("Kit", "d", 980, 470, [("drums_black.png", 260, 205, 0, False)], [Inst("Pads", warn="No drum kit chosen")]),
        p("John", "b", 1080, 540, [("bass_pbass.png", 100, 230, 0, False)], [Inst("Bass")], hears=False),
        p("Sam", "b", 1210, 500, [("bass_ric4001.png", 100, 225, 0, False), v(90)], [Inst("Bass"), Inst("Vocals", fixed=True)]),
        p("Priya", "k", 1320, 540, [("keys.png", 200, 160, 0, False)], [Inst("Keys")]),
    ]

pc = band8()
room_c = room_html(pc, 940, 786)
panel_c = settings_html(pc[0], "Electric")
help_c = helpline("Mason", "2 instruments. Their settings are at the right when selected.", [("Click", "select"), ("Drag the gear", "move in the room")])
C = screen("<b>(c) Eight players at the smallest window, 1240, Player settings open.</b> Eight markers at 168 px or more do not fit one lane of 924 px, so they take two: "
           "in left-to-right order by where each player stands, odd places in the upper lane and even in the lower. Each lane spaces its four markers evenly "
           "(225 px) and nudges them apart. The upper lane keeps its leaders; the lower lane&rsquo;s would run behind the upper markers, so a lower marker&rsquo;s leader is drawn only for the player under the pointer (Mason here) or the selected one, on top. Gear is drawn above the lanes.",
           toolbar(tight=True), room_c, panel_c, help_c, width=1240)

# (d) the empty room
room_d = ('<div class="st-room" style="flex:1"><div class="st-room__img2" style="left:-66px;top:0;width:1572px;height:786px"></div><div class="st-room__shade"></div>'
          '<div class="lr-empty st-emptycard"><div class="lr-empty__title">The room is empty</div><div class="lr-empty__text">Add the first player: who they are, '
          'where they plug in, what they sound like and where they hear.</div><div class="lr-empty__actions"><span class="lr-btn lr-btn--default">Add player</span></div></div></div>')
help_d = helpline("Add player", "Adds a drummer, guitarist, bassist, keyboard player or singer to the room, or brings back a saved player.", [("&#8679;&#8984;N", "")])
D = screen("<b>(d) Empty room (1440).</b> No Player settings until there is a player. One button (the toolbar&rsquo;s Add player is there too, as the empty-state pattern asks).",
           toolbar(empty=True), room_d, "", help_d)


HTML = f"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Live Room: Stage mockups</title>
<link rel="stylesheet" href="tokens.css">
<style>{CSS}</style>
</head>
<body class="lr">
{ICONS}
<div class="mk-cap" style="font-size:15px;color:var(--lr-text-1);font-weight:600">Live Room &middot; Stage tab &middot; revised 2026-12-07, one home per setting (spec: Design/03-stage.md)</div>
{A}
{B}
{C}
{D}
</body>
</html>
"""

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "stage.html")
with open(out, "w") as f:
    f.write(HTML)
print("wrote", os.path.normpath(out), len(HTML))
