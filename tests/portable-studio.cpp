// Run the Linux editor's interaction tests with the in-process controller.
// Only the two OS preferences are simulated. The packaged --smoke uses the
// actual display and menu code, without modifying login items.
#define ASCIISPACE_PORTABLE
#include "../desktop/portable/bridge.h"
static bool wallpaperOn=false, loginOn=false;
int host_autostart(int set) {
    if (set>=0) loginOn=set;
    return loginOn;
}
int host_wallpaper(int set) { wallpaperOn=set; return 1; }

static void checkModels(const StudioModels &models) {
    QFile f("build/portable-fixtures.json");
    if (!f.open(QIODevice::ReadOnly)) qFatal("Missing scene fixtures");
    const auto cases=QJsonDocument::fromJson(f.readAll()).array();
    if (cases.size()!=3*models.catalog["scenes"].toArray().size()) qFatal("Incomplete fixtures");
    QImage rgb(17,7,QImage::Format_RGB888);
    rgb.fill(Qt::green);
    WallSettings menu=wall_defaults();
    for (auto v: cases) {
        const auto example=v.toObject();
        const auto scene=models.validate(example["scene"].toObject());
        const auto line=models.encode(scene,42,1422083400);
        if (line!=example["line"].toString().toLatin1() ||
            !wall_set_scene(&menu,line.constData(),photoData(rgb)))
            qFatal("Scene mismatch: %s vs %s",line.constData(),qPrintable(example["line"].toString()));
    }
    for (auto key: {"size","unknown","ink","motion","fps"}) {
        bool rejected=false;
        try { models.validate({{"id","moth"},{key,1.25}}); }
        catch (const std::runtime_error &) { rejected=true; }
        if (!rejected) qFatal("Invalid setting accepted: %s",key);
    }
    printf("ok: %d JS and C++ scene encodings accepted by the engine\n",int(cases.size()));
}

#include "studio-qt.cpp"
