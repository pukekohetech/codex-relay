import gi
gi.require_version('Gtk','4.0')
from gi.repository import Gtk, GLib
loop=GLib.MainLoop()
picker=Gtk.FileChooserNative.new('Project folder',None,Gtk.FileChooserAction.SELECT_FOLDER,'Select','Cancel')
def done(dialog,response):
    if response==Gtk.ResponseType.ACCEPT:
        print(dialog.get_file().get_path() or '')
    loop.quit()
picker.connect('response',done)
picker.show()
loop.run()
