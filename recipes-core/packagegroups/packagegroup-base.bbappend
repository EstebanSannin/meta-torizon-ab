# meta-torizon-bsp adds mwifiexap to the Wi-Fi packagegroup on every Toradex
# machine. meta-toradex-bsp wrynose-8.0 removed mwifiexconf and that alias (uap0
# is no longer created at boot; hostapd creates it when needed), so nothing
# provides it any more. Drop this once upstream Torizon builds on wrynose-8.0.
RDEPENDS:packagegroup-base-wifi:remove = "mwifiexap"
