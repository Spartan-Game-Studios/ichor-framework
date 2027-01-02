"""Stands in for xdg-desktop-portal on Linux, with nobody to click: answers what `check --dialogs` expects.

    dbus-run-session -- sh -c 'python3 portal.py FOLDER & sleep 1; ./check --dialogs'

Needs python3-dbus and python3-gi. FOLDER gets the file that it picks.
"""
import os
import sys
import urllib.parse

import dbus
import dbus.mainloop.glib
import dbus.service
from gi.repository import GLib

FILE = os.path.join(os.path.abspath(sys.argv[1]), "picked one.txt")
with open(FILE, "w") as f:
    f.write("from the portal")


class Portal(dbus.service.Object):
    def answer(self, sender, options, word):
        path = "/org/freedesktop/portal/desktop/request/%s/%s" % (sender[1:].replace(".", "_"), options["handle_token"])
        request = Request(portal.connection, path)
        code = 1 if word == "close" else 2 if word == "fail" else 0
        uris = dbus.Array(["file://" + urllib.parse.quote(FILE)] if code == 0 else [], signature="s")

        def say():
            request.Response(dbus.UInt32(code), dbus.Dictionary({"choices": dbus.Array([], signature="(ss)"), "uris": uris}, signature="sv"))
            request.remove_from_connection()

        GLib.timeout_add(50, say)
        return dbus.ObjectPath(path)

    @dbus.service.method("org.freedesktop.portal.FileChooser", in_signature="ssa{sv}", out_signature="o", sender_keyword="sender")
    def OpenFile(self, parent, title, options, sender=None):
        word = ""
        if "filters" in options:
            name, globs = options["filters"][0]
            word = str(name)[2:]
            if word == "txt, *.md":
                assert [(int(k), str(g)) for k, g in globs] == [(0, "*.txt"), (0, "*.TXT"), (0, "*.md"), (0, "*.MD")], globs
        return self.answer(sender, options, word)

    @dbus.service.method("org.freedesktop.portal.FileChooser", in_signature="ssa{sv}", out_signature="o", sender_keyword="sender")
    def SaveFile(self, parent, title, options, sender=None):
        return self.answer(sender, options, str(options["current_name"]))


class Request(dbus.service.Object):
    @dbus.service.signal("org.freedesktop.portal.Request", signature="ua{sv}")
    def Response(self, code, results):
        pass


dbus.mainloop.glib.DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
name = dbus.service.BusName("org.freedesktop.portal.Desktop", bus)
portal = Portal(bus, "/org/freedesktop/portal/desktop")
GLib.MainLoop().run()
