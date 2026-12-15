# Tests/plugin_page.py --sound on the band's audio interface instead of the Mac's speakers: six amps (two each of
# Tone King, Nolly, Darkglass), late blocks and underruns over a quiet baseline and over thirty page turns, at the
# buffer size the copy is given and at 64. The copy is muted as ever (LIVEROOM_STUDIO_SILENT: nothing goes to the
# interface's outputs) and takes no input. Only the copy's own data folder is changed (its audio.xml).
#   python3 Tests/plugin_page_interface.py "<device name>" [buffer size, default 256] [--out folder]
import os, re, runpy, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
name = sys.argv[1]; block = sys.argv[2] if len(sys.argv) > 2 and sys.argv[2].isdigit() else '256'
rest = [a for a in sys.argv[3:]] if len(sys.argv) > 2 and sys.argv[2].isdigit() else sys.argv[2:]
original = lr.fixture_band
def fixture_band(session_file, real_plugins=False):
    original(session_file, real_plugins)
    open(lr.DATA + '/audio.xml', 'w').write('<?xml version="1.0" encoding="UTF-8"?>\n\n<DEVICESETUP deviceType="CoreAudio" audioOutputDeviceName="%s"\n'
        '             audioInputDeviceName="" audioDeviceRate="48000.0" audioDeviceBufferSize="%s"/>\n' % (name, block))
lr.fixture_band = fixture_band
sys.argv = [os.path.dirname(os.path.abspath(__file__)) + '/plugin_page.py', '--sound'] + rest
runpy.run_path(sys.argv[0], run_name='__main__')
