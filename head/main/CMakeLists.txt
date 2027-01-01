file(GLOB FONTS "fonts/*.c")
idf_component_register(SRCS "main.c" "battery.c" "face.c" "theme.c" "themes.c" "screens.c" "screen_drive.c" "screen_send.c" "screen_hotspot.c" "screen_load.c" "step.c" "mapview.c" "touch.c" "store.c" "link.c" "map.c" "mapdef.c" "maps.c" "rec.c" "net.c" "wifi.c" "settings.c" "load.c" "appy.c" ${FONTS} INCLUDE_DIRS "."
    EMBED_FILES "../web/page.html.gz" "../web/inter.woff2" "../web/grotesk.woff")
