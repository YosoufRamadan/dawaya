pragma Singleton
import QtQuick
import QtCore

// One place for colors and sizes.
// صباحي: foil-grey background like a blister pack, pharmacy-cross green.
// مسائي: deep blue-grey night background with a softer mint green.
QtObject {
    id: theme

    // Saved choices (look.ini next to the app's settings).
    property Settings prefs: Settings {
        location: StandardPaths.writableLocation(StandardPaths.AppConfigLocation) + "/look.ini"
        property int mode: 0          // 0 = تلقائي (like the phone), 1 = صباحي, 2 = مسائي
        property real textScale: 1.2  // 1.0 عادي, 1.2 كبير, 1.4 كبير جداً
    }

    readonly property bool dark: prefs.mode === 2
                                 || (prefs.mode === 0 && Qt.styleHints.colorScheme === Qt.ColorScheme.Dark)
    readonly property real scale: prefs.textScale

    function setMode(m) { prefs.mode = m }
    function setTextScale(s) { prefs.textScale = s }
    function px(n) { return Math.round(n * scale) }

    readonly property color foil: dark ? "#0F1A22" : "#ECEFF3"
    readonly property color surface: dark ? "#18252F" : "#FFFFFF"
    readonly property color ink: dark ? "#E8EEF2" : "#17212B"
    readonly property color muted: dark ? "#93A3AF" : "#5F6B78"
    readonly property color line: dark ? "#2A3A46" : "#D5DBE3"
    readonly property color pressed: dark ? "#22323E" : "#E3E8EE"

    readonly property color pharmacy: dark ? "#3DCB8C" : "#127A4A"   // main color, also "taken"
    readonly property color pharmacySoft: dark ? "#1D3A30" : "#DCEFE4"
    readonly property color pharmacyInk: dark ? "#0B2219" : "#FFFFFF"
    readonly property color due: dark ? "#F2B33D" : "#F2A20C"         // dose time is now
    readonly property color dueSoft: dark ? "#3A2E14" : "#FDF0D3"
    readonly property color dueText: dark ? "#F7C96B" : "#9A6200"
    readonly property color missed: dark ? "#F07A66" : "#C2412D"
    readonly property color missedSoft: dark ? "#3A1E1A" : "#F7E0DB"
    readonly property color upcoming: dark ? "#C9D3DB" : "#2B3A4A"
    readonly property color upcomingSoft: dark ? "#243340" : "#E3E8EE"

    // Phones keep their system font. (An empty name here made Qt pick any font that had the
    // glyph: emoji in place of digits on iPhone, a slanted serif for digits on Android.)
    readonly property string fontFamily: Qt.platform.os === "windows" ? "Segoe UI" : Qt.application.font.family

    readonly property int textSmall: px(14)
    readonly property int textBody: px(17)
    readonly property int textName: px(20)
    readonly property int textTime: px(24)
    readonly property int textTitle: px(28)

    readonly property int gap: 16

    function statusColor(status) {
        switch (status) {
        case "taken": return pharmacy
        case "due": return due
        case "missed": return missed
        default: return upcoming
        }
    }

    function statusSoft(status) {
        switch (status) {
        case "taken": return pharmacySoft
        case "due": return dueSoft
        case "missed": return missedSoft
        default: return upcomingSoft
        }
    }
}
