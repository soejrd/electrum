"""Test-only scsynth output recording; no changes to application or voice graph."""
import socket, struct, time, sys
sys.path.insert(0, str(__import__('pathlib').Path(__file__).resolve().parents[1]))
from bridge import osc_string

def send(address, *args):
    types=''.join('i' if isinstance(x,int) else 's' for x in args)
    data=osc_string(address)+osc_string(','+types)
    data+=b''.join(struct.pack('>i',x) if isinstance(x,int) else osc_string(x) for x in args)
    socket.socket(socket.AF_INET,socket.SOCK_DGRAM).sendto(data,('127.0.0.1',57140))

if sys.argv[1]=='start':
    directory=sys.argv[2]
    send('/d_load',directory+'/md_panel_test_probe.scsyndef');time.sleep(.2)
    send('/b_alloc',991,65536,2);time.sleep(.2)
    send('/b_write',991,directory+'/audio.wav','wav','int16',0,0,1);time.sleep(.2)
    send('/s_new','md_panel_test_probe',199199,1,0,'buf',991)
else:
    send('/n_free',199199);time.sleep(.2);send('/b_close',991);time.sleep(.2);send('/b_free',991)
