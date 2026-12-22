# fifi: runs before main.py on every start. Keeps the head link alive + lets the display update the Pico over WiFi.
# boot.py and updater.py are only ever changed over USB. See updater.py, tools/fifi.py.
try:
    import updater
    updater.boot()
except Exception as e:      # never keep her from starting
    print("updater:", repr(e))
