#!/usr/bin/env python3
"""dnd.py <file>: drop a file on the Basilisk68k window on $DISPLAY, as an XDND source."""
import subprocess, sys, time, urllib.parse
from Xlib import X, display, protocol

d = display.Display()
a = lambda n: d.intern_atom(n)
target_id = int(subprocess.check_output(['xdotool', 'search', '--name', 'Basilisk68k']).split()[0])
target = d.create_resource_object('window', target_id)
src = d.screen().root.create_window(0, 0, 1, 1, 0, X.CopyFromParent)
src.set_selection_owner(a('XdndSelection'), X.CurrentTime)
uri = ('file://' + urllib.parse.quote(sys.argv[1]) + '\r\n').encode()


def send(kind, data):
    ev = protocol.event.ClientMessage(window=target, client_type=a(kind), data=(32, data))
    target.send_event(ev, event_mask=X.NoEventMask)
    d.flush()


def wait(kind):
    end = time.time() + 10
    while time.time() < end:
        if not d.pending_events():
            time.sleep(0.02)
            continue
        e = d.next_event()
        if e.type == X.SelectionRequest:
            e.requestor.change_property(e.property, e.target, 8, uri)
            e.requestor.send_event(protocol.event.SelectionNotify(
                time=e.time, requestor=e.requestor, selection=e.selection,
                target=e.target, property=e.property))
            d.flush()
        elif e.type == X.ClientMessage and e.client_type == a(kind):
            return e.data[1]
    sys.exit('no ' + kind)


geo = target.translate_coords(d.screen().root, 0, 0)
x, y = -geo.x + 300, -geo.y + 200
send('XdndEnter', [src.id, 5 << 24, a('text/uri-list'), 0, 0])
send('XdndPosition', [src.id, 0, (x << 16) | y, X.CurrentTime, a('XdndActionCopy')])
wait('XdndStatus')
send('XdndDrop', [src.id, 0, X.CurrentTime, 0, 0])
print('dropped, accepted =', wait('XdndFinished'))
