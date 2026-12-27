#pragma once

#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStringList>
#include <QUuid>
#include <algorithm>
#include <functional>
#include <stdexcept>
#include <utility>

// One writer owns this profile. Names are JSON keys so two templates whose
// names differ only by case are distinct on both Windows and macOS.
class StudioLibrary {
    using Object = QJsonObject;
    using Validator = std::function<Object(const Object &)>;
    static constexpr int sessionLimit = 1024*1024;
    static constexpr int pictureLimit = 1280*720*3+64;
    QDir root;
    Validator validate;
    Object data;
    QImage photo;

    static void require(bool ok, const char *why) {
        if (!ok) throw std::runtime_error(why);
    }

    static void checkName(const QString &name) {
        static const QRegularExpression controls("[\\x00-\\x1f\\x7f]");
        require(!name.isEmpty() && name==name.trimmed() && name.toUcs4().size()<=40 &&
                !name.contains(controls), "Use 1 to 40 characters without leading or trailing spaces.");
    }

    static void checkPalettes(const QJsonValue &value) {
        static const QRegularExpression color("\\A#[a-fA-F0-9]{6}\\z");
        const auto entries=value.toArray();
        require(value.isArray() && entries.size()<=100, "Keep up to 100 palettes.");
        QSet<QString> seen;
        for (const auto &entry : entries) {
            const auto item=entry.toObject();
            const auto name=item.value("name").toString();
            checkName(name);
            require(!seen.contains(name), "Duplicate palette name.");
            seen.insert(name);
            for (const QString &key : QStringList{"bg","ink","glow","accent","starColor","moonColor"}) {
                if ((key=="starColor" || key=="moonColor") && !item.contains(key)) continue;
                require(color.match(item.value(key).toString()).hasMatch(), "Invalid palette color.");
            }
        }
    }

    static QByteArray readFile(const QString &path, int limit) {
        QFile f(path);
        require(QFileInfo(path).isFile() && f.open(QIODevice::ReadOnly), "Could not open the selected file.");
        require(f.size()>0 && f.size()<=limit, "Empty or oversized file.");
        const auto bytes=f.read(limit+1);
        require(bytes.size()<=limit && bytes.size()==f.size() && f.error()==QFileDevice::NoError,
                "Could not read the file.");
        return bytes;
    }

    static void writeFile(const QString &path, const QByteArray &bytes) {
        require(!QFileInfo(path).isSymLink(), "Cannot save through a symbolic link.");
        QSaveFile f(path);
        if (!f.open(QIODevice::WriteOnly) || f.write(bytes)!=bytes.size() || !f.commit())
            throw std::runtime_error(f.errorString().toStdString());
    }

    static QImage decode(QByteArray bytes, bool stored) {
        QByteArray format;
        if (stored) format="ppm";
        else if (bytes.startsWith("\x89PNG\r\n\x1a\n")) format="png";
        else if (bytes.startsWith("\xff\xd8\xff")) format="jpeg";
        else if (bytes.startsWith("RIFF") && bytes.mid(8,4)=="WEBP") format="webp";
        else throw std::runtime_error("Choose a PNG, JPEG or WebP picture.");

        QBuffer source(&bytes);
        source.open(QIODevice::ReadOnly);
        QImageReader reader(&source,format);
        reader.setAutoDetectImageFormat(false);
        reader.setAutoTransform(true);
        QSize size=reader.size();
        const QSize box(1280,720);
        require(!size.isEmpty() && size.width()<=65535 && size.height()<=65535 &&
                qint64(size.width())*size.height()<=64*1024*1024,
                "Cannot read this picture or its resolution is too large.");
        if (stored) {
            require(size.boundedTo(box)==size, "Invalid stored picture.");
        } else {
            const bool rotate=reader.transformation().testFlag(QImageIOHandler::TransformationRotate90);
            size.scale(rotate ? box.transposed() : box, Qt::KeepAspectRatio);
            reader.setScaledSize(size.expandedTo(QSize(1,1)));
        }
        auto result=reader.read().convertToFormat(QImage::Format_RGB888);
        require(!result.isNull() && result.size()==result.size().boundedTo(box),
                "Cannot decode this picture.");
        return result;
    }

    // Keep only scaled RGB samples, with no EXIF, filename or row padding.
    // Immutable files let several templates retain a picture across imports.
    static QByteArray encode(const QImage &rgb) {
        QByteArray bytes="P6\n"+QByteArray::number(rgb.width())+" "+QByteArray::number(rgb.height())+"\n255\n";
        bytes.reserve(pictureLimit);
        for (int y=0;y<rgb.height();y++)
            bytes.append(reinterpret_cast<const char *>(rgb.constScanLine(y)),rgb.width()*3);
        return bytes;
    }
    static QString pictureId(const QByteArray &bytes) {
        return QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex());
    }
    QString imageFile(const QString &id) const {
        static const QRegularExpression digest("\\A[a-f0-9]{64}\\z");
        require(digest.match(id).hasMatch() && !QFileInfo(root.filePath("images")).isSymLink(),
                "Invalid stored picture reference.");
        const auto path=root.filePath("images/"+id+".ppm");
        require(!QFileInfo(path).isSymLink(), "Invalid stored picture link.");
        return path;
    }
    QImage loadImage(const QString &id) const {
        auto bytes=readFile(imageFile(id),pictureLimit);
        require(pictureId(bytes)==id, "Stored picture is damaged.");
        return decode(bytes,true);
    }
    static QSet<QString> references(const Object &profile) {
        QSet<QString> ids{profile.value("photo").toString()};
        const auto templates=profile.value("templates").toObject();
        for (const auto &v : templates) ids.insert(v.toObject().value("photo").toString());
        ids.remove(QString());
        return ids;
    }
    void discard(const QString &id) const {
        // A failed cleanup must never turn a committed edit into a failed edit.
        try {
            const auto path=imageFile(id);
            if (pictureId(readFile(path,pictureLimit))==id) QFile::remove(path);
        } catch (const std::runtime_error &) {}
    }

    void commit(const Object &next, const QImage &image) {
        const auto bytes=QJsonDocument(next).toJson(QJsonDocument::Compact);
        require(bytes.size()<=sessionLimit, "The studio library is too large.");
        const auto unused=references(data)-references(next);
        writeFile(root.filePath("session.json"),bytes);
        data=next;
        photo=image;
        for (const auto &id : unused) discard(id);
    }

    void checkEntry(Object &entry) const {
        require(entry.value("scene").isObject(), "Missing scene.");
        const auto scene=validate(entry.value("scene").toObject());
        entry["scene"]=scene;
        if (entry.contains("photo") || scene.value("id")=="image")
            imageFile(entry.value("photo").toString());
    }

public:
    StudioLibrary(const QString &dir, Validator validator) : root(dir), validate(std::move(validator)) {}

    // A missing photo must not block access to unrelated scenes or templates.
    // Return false on recovery and leave the original profile untouched on disk.
    bool open(const Object &fallbackScene, bool defaultEnabled) {
        require(root.isAbsolute() && !QFileInfo(root.filePath("images")).isSymLink() && root.mkpath("images"),
                "Cannot access studio storage.");
        const auto path=root.filePath("session.json");
        Object next{{"scene",fallbackScene},{"enabled",defaultEnabled},
                    {"palettes",QJsonArray()},{"templates",Object()}};
        if (QFileInfo::exists(path)) next=QJsonDocument::fromJson(readFile(path,sessionLimit)).object();
        checkEntry(next);
        checkPalettes(next.value("palettes"));
        auto templates=next.value("templates").toObject();
        require(next.value("enabled").isBool() && next.value("templates").isObject() && templates.size()<=100,
                "Invalid studio session.");
        for (auto it=templates.begin();it!=templates.end();++it) {
            checkName(it.key());
            auto entry=it.value().toObject();
            checkEntry(entry);
            it.value()=entry;
        }
        next["templates"]=templates;
        QImage image;
        bool recovered=false;
        if (next.contains("photo")) {
            try { image=loadImage(next.value("photo").toString()); }
            catch (const std::runtime_error &) {
                if (next.value("scene").toObject().value("id")=="image") {
                    next["scene"]=validate(fallbackScene);
                    next["enabled"]=false;
                }
                next.remove("photo");
                recovered=true;
            }
        }
        data=next;
        photo=image;
        return !recovered;
    }

    const QImage &image() const { return photo; }
    Object state() const {
        auto names=data.value("templates").toObject().keys();
        std::sort(names.begin(),names.end(),[](const auto &a,const auto &b) { return a.localeAwareCompare(b)<0; });
        return {{"scene",data.value("scene")},{"enabled",data.value("enabled")},{"palettes",data.value("palettes")},
                {"templates",QJsonArray::fromStringList(names)},{"hasImage",!photo.isNull()},
                {"hasSourceColors",!photo.isNull()}};
    }

    void importImage(const QString &path) {
        const QFileInfo source(path);
        require(source.isAbsolute() && source.size()<=32*1024*1024, "Choose a local picture up to 32 MiB.");
        const auto imported=decode(readFile(path,32*1024*1024),false);
        const auto pixels=encode(imported);
        const auto id=pictureId(pixels);
        auto next=data;
        next["scene"]=validate({{"id","image"},{"sourceColors",true}});
        next["photo"]=id;
        const auto file=imageFile(id);
        const bool create=!QFileInfo::exists(file);
        if (create) writeFile(file,pixels);
        else {
            const QFileInfo prior(file);
            require(prior.isFile(), "Cannot restore the stored picture.");
            if (prior.size()!=pixels.size() || readFile(file,pictureLimit)!=pixels) {
                // A reimport can repair the exact content referenced by old
                // templates. Preserve the damaged file for manual recovery.
                const auto backup=file+".damaged-"+QUuid::createUuid().toString(QUuid::WithoutBraces);
                require(QFile::rename(file,backup),"Cannot preserve the damaged picture.");
                try { writeFile(file,pixels); }
                catch (...) { QFile::rename(backup,file); throw; }
            }
        }
        try { commit(next,imported); }
        catch (...) {
            if (create && !references(data).contains(id)) discard(id);
            throw;
        }
    }

    void update(const Object &edit) {
        auto next=data;
        QImage image=photo;
        if (edit.size()==1 && edit.contains("palettes")) {
            checkPalettes(edit.value("palettes"));
            next["palettes"]=edit.value("palettes");
        } else if (edit.contains("scene") || edit.contains("enabled")) {
            require(edit.size()==int(edit.contains("scene"))+int(edit.contains("enabled")), "Unexpected setting.");
            if (edit.contains("enabled")) {
                require(edit.value("enabled").isBool(), "Invalid wallpaper switch.");
                next["enabled"]=edit.value("enabled");
            }
            if (edit.contains("scene")) {
                require(edit.value("scene").isObject(), "Invalid scene.");
                next["scene"]=validate(edit.value("scene").toObject());
                require(next.value("scene").toObject().value("id")!="image" || !photo.isNull(), "Import a picture first.");
            }
        } else {
            require(edit.size()==1, "Choose one library action.");
            auto templates=next.value("templates").toObject();
            const auto name=edit.constBegin().value().toString();
            checkName(name);
            if (edit.contains("save")) {
                require(templates.size()<100 || templates.contains(name), "Keep up to 100 templates.");
                Object entry{{"scene",next.value("scene")}};
                if (entry.value("scene").toObject().value("id")=="image") entry["photo"]=next.value("photo");
                templates[name]=entry;
            } else if (edit.contains("load") || edit.contains("remove")) {
                require(templates.contains(name), "Template not found.");
                if (edit.contains("remove")) templates.remove(name);
                else {
                    const auto entry=templates.value(name).toObject();
                    next["scene"]=entry.value("scene");
                    if (entry.contains("photo")) {
                        image=loadImage(entry.value("photo").toString());
                        next["photo"]=entry.value("photo");
                    }
                }
            } else throw std::runtime_error("Unknown library action.");
            next["templates"]=templates;
        }
        commit(next,image);
    }
};
