// Integration check for the real widgets and controller, with no display server.
#define ASCIISPACE_STUDIO_TEST
#include "../desktop/native/main.cpp"
#include "slider-value.h"

static void check(bool result, const QString &reason) {
    if (!result) {
        fprintf(stderr,"Studio test failed: %s\n",qPrintable(reason));
        std::exit(1);
    }
}
template<class F> void waitFor(F predicate,const QString &label) {
    QElapsedTimer t;
    t.start();
    while (!predicate() && t.elapsed()<7000) {
        QApplication::processEvents(QEventLoop::AllEvents,20);
        QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
        QThread::msleep(5);
    }
    check(predicate(),label);
}
static Json readObject(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}
static void checkUpdates() {
    check(!QCoreApplication::applicationVersion().isEmpty(),"embedded studio version");
    for (QString suffix:{"windows-x64.msi","macos-universal.dmg","linux-x86_64.tar.gz","linux-amd64.deb"}) {
        const auto name="asciispace-0.16.0-"+suffix;
        const auto href=Updates::repo+"/releases/download/v0.16.0/"+name;
        Json asset{{"name",name},{"state","uploaded"},{"size",123},{"browser_download_url",href}};
        Json release{{"tag_name","v0.16.0"},{"draft",false},{"prerelease",false},{"assets",Array{asset}}};
        auto available=Updates::inspect(release,"0.9.9",suffix);
        check(available.newer && available.download.toString()==href,"platform package");
        check(!Updates::inspect(release,"0.16.0",suffix).newer,"same version");
        check(!Updates::inspect(release,"0.17.0",suffix).newer,"no downgrade");
        check(Updates::inspect(release,"0.15.0","").download.isEmpty(),"managed installation");
        check(Updates::inspect(release,"0.15.0","other").download.isEmpty(),"missing package");
        asset["browser_download_url"]="https://example.org/"+name;
        release["assets"]=Array{asset};
        check(Updates::inspect(release,"0.15.0",suffix).download.isEmpty(),"unexpected URL");
        release["prerelease"]=true;
        check(!Updates::inspect(release,"0.15.0",suffix).newer,"ignore prereleases");
        release["prerelease"]=false;
        release["tag_name"]="v0.16.0-beta";
        check(!Updates::inspect(release,"0.15.0",suffix).newer,"ignore nonstable tags");
    }
}
int main(int argc,char **argv) {
    QTemporaryDir root;
    check(root.isValid(),"temporary profile");
    for (auto v: {"HOME","XDG_CONFIG_HOME","XDG_STATE_HOME","XDG_DATA_HOME","XDG_RUNTIME_DIR","XDG_CACHE_HOME"})
        qputenv(v,root.path().toUtf8());
    qputenv("ASCIISPACE_BACKEND","kde");
    qputenv("QT_QPA_PLATFORM","offscreen");
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    configureApp(app);
    checkUpdates();
#ifdef ASCIISPACE_PORTABLE
    PortableSession session(root.path()+"/asciispace");
    checkModels(session.models);
    auto legacyMenu=wall_defaults();
    legacyMenu.shape=1;
    session.open(legacyMenu,false);
    Studio ui(session);
#else
    Studio ui(QStandardPaths::findExecutable("node"),QFileInfo("desktop/studio.mjs").absoluteFilePath());
#endif
    ui.resize(828,576);
    ui.show();
    const auto capture=[&](QString name) {
        if (argc==2) {
            QDir().mkpath(argv[1]);
            check(ui.grab().save(QDir(argv[1]).filePath(name+".png")),"screenshot");
        }
    };
    auto click=[&](const QString &key) {
        auto *b=ui.findChild<QAbstractButton*>(key);
        check(b && b->isVisible() && b->isEnabled(),"button "+key);
        b->click();
        app.processEvents();
    };
    auto *preview=dynamic_cast<Preview *>(ui.findChild<QWidget*>("preview"));
    waitFor([&]{return preview && !preview->frame.isNull();},"first preview");
    auto *tab=ui.findChild<QPushButton*>("tabImage");
    auto *picture=ui.findChild<QPushButton*>("scene-image");
    auto *wallpaper=ui.findChild<QCheckBox*>("wallpaper");
    check(tab && picture && !picture->isVisible() && wallpaper,"studio controls");
    if (QFontDatabase::hasFamily("DejaVu Sans Mono"))
        check(QFontInfo(tab->font()).fixedPitch(),"monospace controls");
    check(!ui.findChild<QPushButton*>("groupImage"),"no duplicate picture category");
    const auto layoutCheck=[&] {
        const auto background=ui.grab().toImage();
        check(background.pixelColor(1,1)==Qt::black,"black studio background");
        check(tab->grab().toImage().pixelColor(8,8)==Qt::white,"white active tab");
        check(tab->mapTo(&ui,QPoint()).x()>preview->mapTo(&ui,QPoint(preview->width(),0)).x(),"separate columns");
        auto *last=ui.findChild<QPushButton*>("scene-peaks");
        check(last && last->mapTo(&ui,last->rect().bottomRight()).y()<ui.height(),"classic rows fit");
        check(preview->width()>=330 && qAbs(preview->height()-preview->heightForWidth(preview->width()))<=1,"preview fits column");
    };
    layoutCheck();
    capture("studio");
    ui.resize(1160,780);
    app.processEvents();
    layoutCheck();
    capture("wide");
    ui.resize(956,1048);
    app.processEvents();
    check(preview->width()>900 && tab->mapTo(&ui,QPoint()).y()>preview->mapTo(&ui,preview->rect().bottomLeft()).y(),
          "full width preview above controls in tall tiles");
    capture("tall");
    click("expand");
    check(preview->size()==ui.size(),"full screen from tall tile");
    preview->expand();
    ui.resize(780,530);
    app.processEvents();
    layoutCheck();
    capture("compact");
    ui.resize(828,576);
    click("tabMotion");
    capture("motion");
    click("tabSeasons");
    capture("seasons");
    click("tabImage");
    auto first=preview->frame;
    waitFor([&]{return first!=preview->frame;},"moving preview");
    click("pause");
    const auto data=root.path()+"/asciispace/";
    const auto saved=[&]{return readObject(data+"session.json")["scene"].toObject();};
    auto *scale=ui.findChild<QSlider*>("size");
    check(scale,"scale");
    scale->setValue(200);
    app.processEvents();
    check(readableSliderValue(ui),"slider text visible at 200%");
    scale->setValue(117);
    waitFor([&]{return saved()["size"].toInt()==117;},"persist slider");
#ifdef ASCIISPACE_PORTABLE
    const auto loginEnabled=[] { return loginOn; };
    const auto wallpaperEnabled=[] { return wallpaperOn; };
    const auto savedPalette=[&]{return !readObject(data+"session.json")["palettes"].toArray().isEmpty();};
    const auto savedTemplate=[&]{return !readObject(data+"session.json")["templates"].toObject().isEmpty();};
    const bool canImport=true;
#else
    const auto loginEnabled=[&]{return QFile::exists(root.path()+"/autostart/asciispace.desktop");};
    const auto wallpaperEnabled=[&]{return QFile::exists(data+"frame.bmp");};
    const auto savedPalette=[&]{return QFile::exists(data+"palettes.json");};
    const auto savedTemplate=[&]{return !QDir(data+"templates").entryList(QDir::Files).isEmpty();};
    const bool canImport=!QStandardPaths::findExecutable("ffmpeg").isEmpty();
#endif
    click("autostart");
    waitFor([&]{return ui.isEnabled() && loginEnabled();},"autostart on");
    click("autostart");
    waitFor([&]{return ui.isEnabled() && !loginEnabled();},"autostart off");
    click("wallpaper");
    waitFor([&]{return ui.isEnabled() && wallpaperEnabled();},"wallpaper on");
    check(wallpaper->isChecked() && wallpaper->text()=="On","active wallpaper switch");
    click("wallpaper");
    waitFor([&]{return ui.isEnabled() && !wallpaperEnabled();},"wallpaper off");
    check(!wallpaper->isChecked() && wallpaper->text()=="Off","inactive wallpaper switch");
    click("crop");
    waitFor([&]{return preview->oneToOne;},"actual pixels");
    click("fit");
    waitFor([&]{return !preview->oneToOne;},"scale to fit");
    click("expand");
    check(ui.isFullScreen(),"full screen");
    check(preview->size()==ui.size(),"full screen preview fills the window");
    capture("full");
    preview->expand();
    check(!ui.isFullScreen(),"return from full screen");
    ui.resize(936,635);
    int count=0;
    for (const auto &group: {"Space","Ocean","Animals","Nature","Architecture","Classics"}) {
        click(QString("group")+group);
        for (auto *b : ui.findChildren<QPushButton*>(QRegularExpression("^scene-"))) {
            if (!b->isVisible()) continue;
            const auto before=preview->frame.cacheKey();
            b->click();
            waitFor([&]{return preview->frame.cacheKey()!=before;},b->objectName());
            if (b->objectName()=="scene-willow") capture("willow");
            if (b->objectName()=="scene-lionfish") capture("lionfish");
            if (b->objectName()=="scene-hamster") capture("hamster");
            if (b->objectName()=="scene-jupiter") {
                capture("jupiter");
                click("tabMotion");
                auto *rate=ui.findChild<QComboBox*>("orbitSpeed");
                check(rate,"orbit control");
                rate->setCurrentIndex(rate->count()-1);
                capture("orbit");
            }
            ++count;
        }
    }
    check(count==46,"scene count "+QString::number(count));
    const auto previous=preview->frame.cacheKey();
    click("scene-moth");
    waitFor([&]{return preview->frame.cacheKey()!=previous;},"restore moth preview");
    check(ui.findChild<QSlider*>("size")->value()==117,"remember edits");
    auto *reset=ui.findChild<QPushButton*>("originalColors");
    check(reset && !reset->isVisible(),"hide redundant color reset");
    click("inkLabel");
    auto *picker=qobject_cast<QColorDialog*>(app.activeModalWidget());
    check(picker,"color label opens picker");
    if (argc==2) check(picker->grab().save(QDir(argv[1]).filePath("color.png")),"color screenshot");
    picker->setCurrentColor(QColor("#40FF80"));
    picker->accept();
    check(reset->isVisible(),"color reset available after edit");
    click("originalColors");
    check(ui.findChild<QLineEdit*>("inkHex")->text()=="#F8E6FF","restore scene color");
    click("tabPalettes");
    auto *palette=ui.findChild<QLineEdit*>("paletteName");
    check(palette,"palette name");
    palette->setText("test");
    click("savePalette");
    waitFor([&]{return ui.isEnabled() && savedPalette();},"save palette");
    capture("palettes");
    QTimer::singleShot(30,[&]{
        QWidget *dialog=app.activeModalWidget();
        check(dialog,"templates dialog");
        if (argc==2) check(dialog->grab().save(QDir(argv[1]).filePath("templates.png")),"templates screenshot");
        dialog->findChild<QLineEdit*>("templateName")->setText("test scene");
        dialog->findChild<QPushButton*>("saveTemplate")->click();
    });
    click("templates");
    waitFor([&]{return ui.isEnabled() && savedTemplate();},"save template");
    const QString png=root.path()+"/studio.png";
    auto fileAction=[&](QString key) {
        QTimer::singleShot(70,[&] {
            auto *dialog=qobject_cast<QFileDialog*>(app.activeModalWidget());
            check(dialog,"file dialog");
            if (argc==2) check(dialog->grab().save(QDir(argv[1]).filePath(key+".png")),"file screenshot");
            dialog->setDirectory(root.path());
            auto *entry=dialog->findChild<QLineEdit*>("fileNameEdit");
            check(entry,"file name editor");
            entry->setText("studio.png");
            check(dialog->selectedFiles()==QStringList{png},"file name");
            QMetaObject::invokeMethod(dialog,"accept",Qt::QueuedConnection);
        });
        click(key);
        waitFor([&]{return ui.isEnabled();},key);
    };
    fileAction("savePng");
    check(QImage(png).size()==QSize(1920,1080),"export");
    if (canImport) {
        const auto beforeImage=preview->frame.cacheKey();
        fileAction("import");
        waitFor([&]{return saved()["id"]=="image";},"import");
        waitFor([&]{return ui.findChild<QPushButton*>("tabFraming")->isChecked();},"framing");
        const auto initial=saved();
        check(initial["sourceColors"].toBool(),"new photo uses source colors");
        waitFor([&]{return preview->frame.cacheKey()!=beforeImage;},"image preview");
        check(picture->isVisible() && picture->isChecked(),"imported image in classics");
        capture("image");
        click("framing2");
        ui.findChild<QSlider*>("alignX")->setValue(37);
        ui.findChild<QSlider*>("size")->setValue(124);
        click("tabMotion");
        click("shimmer");
        click("tabImage");
        const auto originalChecked=[&]{return ui.findChild<QPushButton*>("originalColors")->isChecked();};
        check(originalChecked(),"photo colors indicator");
        click("invert");
        check(!originalChecked(),"inverted colors indicator");
        click("tabPalettes");
        click("palette1");
        waitFor([&]{return saved()["sourceColors"]==false;},"photo palette");
        check(saved()["bg"]!=initial["bg"],"palette background");
        click("tabImage");
        click("originalColors");
        waitFor([&]{return saved()["sourceColors"]==true;},"restore source colors");
        const auto restored=saved();
        check(originalChecked(),"restored colors indicator");
        capture("original-colors");
        check(restored["bg"]==initial["bg"] && restored["invert"]==false,"restore background and inversion");
        check(restored["framing"]==2 && restored["alignX"]==37 && restored["size"]==124 &&
              restored["shimmer"]==true,"preserve framing, scale and motion");
        click("scene-moth");
        click("scene-image");
        check(picture->isChecked(),"return to imported photo");
        click("tabImage");
        click("ink");
        auto *picker=qobject_cast<QColorDialog*>(app.activeModalWidget());
        check(picker,"text color picker");
        picker->setCurrentColor(QColor("#40FF80"));
        waitFor([&]{return saved()["sourceColors"]==false;},"preview text color");
        picker->reject();
        waitFor([&]{return saved()==restored;},"cancel restores source colors");
        auto *hex=ui.findChild<QLineEdit*>("glowHex");
        check(hex,"glow color field");
        hex->textEdited("#40FF80");
        waitFor([&]{return saved()["glow"]=="#40FF80" && saved()["sourceColors"]==false;},"custom glow");
        Settings legacy;
        legacy.setScene(saved(),{},"kde",false);
        legacy.findChild<QPushButton*>("tabImage")->click();
        check(!legacy.findChild<QPushButton*>("originalColors"),"old pictures cannot recover missing colors");
        bool hint=false;
        for (auto *label : legacy.findChildren<QLabel*>())
            hint|=label->text().contains("original image again");
        check(hint,"legacy picture reimport hint");
    }
    click("groupNature");
    click("scene-willow");
    auto *wind=ui.findChild<QSlider*>("wind");
    auto *flies=ui.findChild<QSlider*>("fireflies");
    check(wind && flies && flies->value()==120 && flies->maximum()==600,"nature controls");
    wind->setValue(91);
    flies->setValue(218);
#ifdef ASCIISPACE_PORTABLE
    click("interact");
#endif
    click("gust");
    waitFor([&]{return saved()["wind"]==91 && saved()["fireflies"]==218;},"persist nature");
    auto frame=preview->frame;
    waitFor([&]{return preview->frame!=frame;},"gust preview");
    click("pause");
    QTimer::singleShot(30,[&]{
        QWidget *dialog=app.activeModalWidget();
        check(dialog,"load template");
        dialog->findChild<QListWidget*>("templateList")->setCurrentRow(0);
        dialog->findChild<QPushButton*>("loadTemplate")->click();
    });
    click("templates");
    waitFor([&]{return ui.isEnabled() && saved()["id"]=="moth";},"leave nature via template");
    click("groupNature");
    click("scene-wheat");
    waitFor([&]{return saved()["id"]=="wheat";},"return to nature");
    check(saved()["wind"]==91 && saved()["fireflies"]==218,"shared wind and fireflies");
#ifdef ASCIISPACE_PORTABLE
    check(saved()["interact"]==false,"remember disabled mouse");
#endif
    click("groupArchitecture");
    const auto beforeArchitecture=preview->frame.cacheKey();
    click("scene-lighthouse");
    waitFor([&]{return preview->frame.cacheKey()!=beforeArchitecture;},"lighthouse preview");
    capture("architecture");
    auto *minutes=ui.findChild<QSlider*>("timeOfDay");
    check(minutes && minutes->value()==1215,"initial clock");
    minutes->setValue(355);
    ui.findChild<QSlider*>("birds")->setValue(7);
    check(ui.findChild<QSpinBox*>("timeOfDayValue")->text()=="05:55","clock format");
    waitFor([&]{return saved()["timeOfDay"]==355 && saved()["dayCycle"]==false;},"hold time");
    click("scene-pagoda");
    waitFor([&]{return saved()["id"]=="pagoda" && saved()["birds"]==7 && saved()["timeOfDay"]==355;},"shared clock and birds");
    click("dayCycle");
    waitFor([&]{return saved()["dayCycle"]==true;},"resume daylight");
    click("groupClassics");
    click("scene-moth");
    auto *number=ui.findChild<QSpinBox*>("sizeValue");
    number->setFocus();
    number->findChild<QLineEdit*>()->setText("93%");
#ifdef ASCIISPACE_PORTABLE
    const auto file=data+"session.json";
    check(QFile::rename(file,file+".old") && QDir().mkdir(file),"simulate failed save");
    ui.quitAfterSaving();
    check(ui.isVisible() && ui.isEnabled() && number->value()==93,"retain edit after failed save");
    check(QDir().rmdir(file) && QFile::rename(file+".old",file),"restore writable session");
#endif
    ui.close();
    waitFor([&]{return !ui.isVisible();},"close");
    check(saved()["id"]=="moth" && saved()["size"]==93,"flush on close");
#ifdef ASCIISPACE_PORTABLE
    {
        QTimer deadline;
        QObject::connect(&deadline,&QTimer::timeout,[]{QCoreApplication::exit(1);});
        deadline.start(2000);
        QTimer::singleShot(0,&ui,&Studio::quitAfterSaving);
        check(app.exec()==0,"quit from the tray when already hidden");
    }
    ui.reopen();
    check(ui.isVisible() && ui.isEnabled(),"reopen studio");
    ui.findChild<QComboBox*>("resolution")->setCurrentIndex(1);
    const auto last=root.path()+"/last.png";
    QTimer::singleShot(20,[&]{
        auto *dialog=qobject_cast<QFileDialog*>(app.activeModalWidget());
        check(dialog,"export while quitting");
        dialog->setDirectory(root.path());
        dialog->findChild<QLineEdit*>("fileNameEdit")->setText("last.png");
        QMetaObject::invokeMethod(dialog,"accept",Qt::QueuedConnection);
    });
    ui.findChild<QPushButton*>("savePng")->click();
    check(!ui.isEnabled(),"export pending");
    ui.quitAfterSaving();
    QTimer::singleShot(10000,&app,[]{QCoreApplication::exit(1);});
    check(app.exec()==0 && QImage(last).size()==QSize(3840,2160),"quit after saving 4K");
#endif
    puts("ok: 46 native scenes, editing, autostart, wallpaper, templates, palettes, export and close");
}
