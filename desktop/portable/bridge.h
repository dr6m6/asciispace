#pragma once
#include "host.h"
#include "models.h"
#include "library.h"

inline WallPhoto photoData(const QImage &image) {
    return {image.constBits(),image.width(),image.height(),int(image.bytesPerLine()),image.cacheKey()};
}

class PortableSession {
    using Object=QJsonObject;
    double at=0,utc=0;
    int rate=1;
    static double currentUtc() { return QDateTime::currentMSecsSinceEpoch()/1000.; }

    void stage(bool reset=false) {
        const auto scene=library.state()["scene"].toObject();
        const int speed=scene.value("orbitSpeed").toInt(1);
        if (reset || speed!=rate) {
            double now=wall_time();
            utc=reset || rate==1 ? currentUtc() : utc+qMax(0.,now-at)*rate;
            at=now;
            rate=speed;
        }
        if (!wall_set_scene(&menu,models.encode(scene,at,utc).constData(),photoData(library.image())))
            throw std::runtime_error("Cannot render this wallpaper.");
        if (scene["id"]=="hamster") {
            menu.coat=-1;
            for (int i=0;i<models.catalog["coats"].toArray().size();i++) {
                auto colors=models.coat(i);
                if (scene["ink"]==colors["ink"] && scene["glow"]==colors["glow"] &&
                    scene["accent"]==colors["accent"]) menu.coat=i;
            }
        }
    }

    Object migrate(WallSettings previous) const {
        auto s=models.defaults(previous.shape);
        s["size"]=qMin(200,s["size"].toInt()*previous.scale/100);
        s["motionSpeed"]=qMin(200,s["motionSpeed"].toInt()*previous.speed/100);
        if (s["id"]=="hamster") {
            auto colors=models.coat(previous.coat);
            for (auto it=colors.begin();it!=colors.end();++it) s[it.key()]=it.value();
        }
        if (s.contains("tracks")) s["tracks"]=bool(previous.tracks);
        if (s.contains("interact")) s["interact"]=bool(previous.interact);
        return s;
    }

public:
    StudioModels models;
    StudioLibrary library;
    WallSettings menu=wall_defaults();
    bool enabled=false;

    explicit PortableSession(const QString &dir) :
        library(dir,[this](const Object &scene) { return models.validate(scene); }) {}

    bool open(WallSettings previous,bool defaultEnabled) {
        const bool intact=library.open(migrate(previous),defaultEnabled);
        stage(true);
        return intact;
    }

    bool activate() {
        if (library.state()["enabled"].toBool()) enabled=host_wallpaper(1);
        return enabled || !library.state()["enabled"].toBool();
    }

    Object state() const {
        auto s=library.state();
        s["imageKey"]=library.image().cacheKey();
        const int login=host_autostart(-1);
        s["enabled"]=enabled;
        s["autostart"]=login>0;
        s["autostartAvailable"]=login>=0;
#ifdef Q_OS_MACOS
        s["backend"]="macos";
#else
        s["backend"]="windows";
#endif
        return s;
    }

    Object dispatch(const Object &request) {
        const auto op=request.value("op");
        Object result;
        if (op=="init") result=models.catalog;
        else if (op=="import") {
            library.importImage(request.value("path").toString());
            stage();
        } else if (op=="update") {
            auto edit=request.value("edit").toObject();
            if (edit.contains("autostart")) {
                const bool on=edit["autostart"].toBool();
                if (host_autostart(on)!=int(on))
                    throw std::runtime_error("Could not change Start at login. Check system settings.");
            } else if (edit.contains("enabled")) {
                const bool on=edit["enabled"].toBool();
                if (!host_wallpaper(on)) throw std::runtime_error("Cannot attach to the desktop.");
                try { library.update(edit); }
                catch (...) { host_wallpaper(enabled); throw; }
                enabled=on;
            } else {
                library.update(edit);
                if (edit.contains("scene") || edit.contains("load")) stage(edit.contains("load"));
            }
        } else if (op!="state") throw std::runtime_error("Unknown studio action.");
        result["state"]=state();
        return result;
    }

    // Use the same orbit clock as the desktop, even between slider edits.
    qint64 orbitTime(const Object &s) const {
        if (s.value("orbitSpeed").toInt()<=1 || rate<=1) return qint64(currentUtc());
        double dt=qMax(0.,wall_time()-at);
        if (!s.value("shimmer").toBool() && (s.value("snow").toInt() ||
            (s.value("stars").toBool() && (s.value("starTwinkle").toBool() || s.value("starDrift").toBool())))) {
            const int fps=qMin(30,1+rate/20);
            dt=std::floor(dt*fps)/fps;
        }
        return qint64(utc+dt*rate);
    }

    QByteArray encode(const Object &scene) const { return models.encode(scene,at,utc); }
};

// Snapshot the scene and immutable photo on the GUI thread. A single worker
// owns frame.c, separate from the desktop's renderer and input state in wall.c.
class Bridge : public QObject {
    using Object=QJsonObject;
    using Reply=std::function<void(const Object &,const QByteArray &)>;
    PortableSession &session;
    QThreadPool pool;
    int jobs=0;
    void render(const Object &request,const Reply &reply) {
        const auto scene=session.models.validate(request.value("scene").toObject());
        auto encoded=session.encode(scene);
        if (scene.contains("wind") && request.contains("gust"))
            encoded+=" "+QByteArray::number(request["gust"].toDouble(),'f',9);
        const auto image=session.library.image();
        const int width=request.value("width").toInt(800);
        const bool crop=request.value("crop").toBool();
        const double time=request.value("time").toDouble();
        const bool jupiter=scene["id"]=="jupiter";
        const qint64 utc=jupiter ? request.value("utc").toInteger(session.orbitTime(scene)) : 0;
        if (width!=800 && width!=1920 && width!=3840) throw std::runtime_error("Invalid resolution.");
        ++jobs;
        pool.start([=]{
            Object result;
            QByteArray bytes;
            QImage frame(width,width*9/16,QImage::Format_RGB32);
            if (!wall_frame(reinterpret_cast<uint32_t *>(frame.bits()),width,crop,encoded.constData(),photoData(image),time,utc))
                result["error"]="Cannot draw this scene.";
            else if (width==800) {
                bytes=QByteArray(reinterpret_cast<const char *>(frame.constBits()),frame.sizeInBytes());
                if (jupiter) result["utc"]=utc;
            } else {
                QBuffer out(&bytes);
                out.open(QIODevice::WriteOnly);
                if (!frame.save(&out,"PNG")) result["error"]="Cannot encode the PNG.";
            }
            QMetaObject::invokeMethod(this,[=]{
                --jobs;
                reply(result,bytes);
            },Qt::QueuedConnection);
        });
    }
public:
    static constexpr int previewOffset=0;
    std::function<void(QString)> failed;
    explicit Bridge(PortableSession &session) : session(session) { pool.setMaxThreadCount(1); }
    ~Bridge() override { pool.waitForDone(); }
    bool idle() const { return !jobs; }

    void send(const Object &request,const Reply &reply) {
        Object result;
        try {
            const auto op=request.value("op");
            if (op=="preview" || op=="export") return render(request,reply);
            result=session.dispatch(request);
        } catch (const std::exception &e) {
            result["error"]=QString::fromUtf8(e.what());
        }
        reply(result,{});
    }
};
