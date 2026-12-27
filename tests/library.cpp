#include "../desktop/portable/library.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <cstdio>

static void check(bool ok, const char *why) {
    if (!ok) throw std::runtime_error(why);
}

static QJsonObject validate(const QJsonObject &scene) {
    check(scene["id"]=="image" || scene["id"]=="moth","unknown scene");
    return scene;
}

template<class Action>
static void rejected(StudioLibrary &lib, Action act) {
    const auto state=lib.state();
    const auto image=lib.image();
    try { act(); }
    catch (const std::runtime_error &) {
        check(state==lib.state() && image==lib.image(),"rejected edit must not change memory");
        return;
    }
    throw std::runtime_error("invalid edit accepted");
}

int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    QTemporaryDir root;
    check(root.isValid(),"temporary profile");
    StudioLibrary lib(root.path(),validate);
    const QJsonObject moth{{"id","moth"}}, image{{"id","image"},{"sourceColors",true}};
    lib.open(moth,false);
    rejected(lib,[&]{lib.update({{"scene",image},{"enabled",true}});});
    rejected(lib,[&]{lib.update({{"scene",QJsonObject{{"id","bogus"}}}});});
    rejected(lib,[&]{lib.update({{"save"," Bad "}});});
    rejected(lib,[&]{lib.update({{"save",QString(41,'a')}});});
    rejected(lib,[&]{lib.update({{"palettes",QJsonArray{false}}});});
    QJsonArray colors{QJsonObject{{"name","warm"},{"ink","#ffcc01"},{"glow","#ffaa00"},
                                  {"bg","#221100"},{"accent","#ffeebb"}}};
    lib.update({{"palettes",colors}});
    rejected(lib,[&]{lib.update({{"palettes",QJsonArray{colors.first(),colors.first()}}});});
    lib.update({{"scene",moth},{"enabled",true}});
    lib.update({{"save","test"}});
    auto images=[&] { return QDir(root.filePath("images")).entryList(QDir::Files); };
    const auto path=root.filePath("photo.png");
    QImage input(113,200,QImage::Format_RGB888);
    input.fill(QColor("#804088"));
    check(input.save(path),"encode png");
    lib.importImage(path);
    const auto first=lib.image();
    check(first.format()==QImage::Format_RGB888 && first.height()==720 && first.width()%4,
          "portrait with row padding");
    check(first.pixelColor(0,0)==QColor("#804088") && lib.state()["scene"]==image,"RGB source colors");
    lib.update({{"save","Test"}});
    lib.update({{"save","../foo:bar"}});
    check(images().size()==1,"templates share one immutable picture");
    input.fill(Qt::cyan);
    check(input.save(path),"overwrite original");
    lib.importImage(path);
    check(lib.image()!=first && images().size()==2,"retain image referenced by template");
    lib.update({{"scene",moth}});
    StudioLibrary restored(root.path(),validate);
    restored.open(moth,false);
    check(restored.state()==lib.state() && restored.image()==lib.image(),"restart");
    restored.update({{"load","test"}});
    check(restored.state()["scene"]==moth,"distinct names on case-insensitive filesystems");
    restored.update({{"load","Test"}});
    check(restored.image()==first && images().size()==1,"lossless template restore");
    restored.update({{"remove","Test"}});
    rejected(restored,[&]{restored.update({{"load","Test"}});});
    restored.update({{"remove","../foo:bar"}});
    check(images().size()==1,"keep current picture after template deletion");
    rejected(restored,[&]{restored.importImage(root.filePath("session.json"));});
    const auto session=root.filePath("session.json"), backup=session+".backup";
    check(QFile::rename(session,backup) && QDir().mkdir(session),"simulate failed save");
    rejected(restored,[&]{restored.importImage(path);});
    check(images().size()==1,"roll back failed import");
    check(QDir().rmdir(session) && QFile::rename(backup,session),"restore session");

    restored.update({{"save","damaged"}});
    QFile damaged(root.filePath("images/"+images().first()));
    check(damaged.open(QIODevice::WriteOnly) && damaged.write("changed")==7,"replace stored file");
    damaged.close();
    StudioLibrary recovery(root.path(),validate);
    check(!recovery.open(moth,true) && recovery.state()["scene"]==moth &&
          recovery.state()["enabled"]==false && recovery.state()["palettes"].toArray()==colors &&
          recovery.state()["templates"]==restored.state()["templates"],"recover library with missing photo");
    restored.importImage(path);
    rejected(restored,[&]{restored.update({{"load","damaged"}});});
    restored.update({{"remove","damaged"}});
    check(damaged.exists() && images().size()==2,"do not remove a changed file");
    input.fill(QColor("#804088"));
    check(input.save(path),"restore original photo");
    recovery.importImage(path);
    check(recovery.image()==first && images().filter(".damaged-").size()==1,"reimport and retain damaged copy");
    input.fill(Qt::cyan);
    check(input.save(path),"restore color test input");

    for (auto codec : {"jpeg","webp"}) {
        if (!QImageReader::supportedImageFormats().contains(codec) && !app.arguments().contains("--require-formats")) continue;
        check(input.save(path,codec),"image plugin");
        restored.importImage(path);
        check(!restored.image().isNull() && restored.image().pixelColor(0,0).green()>240,"color import");
    }
    puts("ok: portable session, palettes, templates, image imports and failed writes");
}
