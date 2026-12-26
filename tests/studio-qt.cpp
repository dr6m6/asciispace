// Integration check for the real widgets and controller, with no display server.
#define ASCIISPACE_STUDIO_TEST
#include "../desktop/native/main.cpp"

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
    Studio ui(QStandardPaths::findExecutable("node"),QFileInfo("desktop/studio.mjs").absoluteFilePath());
    ui.resize(1160,780);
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
    capture("studio");
    auto first=preview->frame;
    waitFor([&]{return first!=preview->frame;},"moving preview");
    click("pause");
    const auto data=root.path()+"/asciispace/";
    const auto saved=[&]{return readObject(data+"session.json")["scene"].toObject();};
    auto *scale=ui.findChild<QSlider*>("size");
    check(scale,"scale");
    scale->setValue(117);
    waitFor([&]{return saved()["size"].toInt()==117;},"persist slider");
    click("autostart");
    waitFor([&]{return ui.isEnabled() && QFile::exists(root.path()+"/autostart/asciispace.desktop");},"autostart on");
    click("autostart");
    waitFor([&]{return ui.isEnabled() && !QFile::exists(root.path()+"/autostart/asciispace.desktop");},"autostart off");
    click("wallpaper");
    waitFor([&]{return ui.isEnabled() && QFile::exists(data+"frame.bmp");},"wallpaper on");
    click("wallpaper");
    waitFor([&]{return ui.isEnabled() && !QFile::exists(data+"frame.bmp");},"wallpaper off");
    click("crop");
    waitFor([&]{return preview->oneToOne;},"actual pixels");
    click("fit");
    waitFor([&]{return !preview->oneToOne;},"scale to fit");
    click("expand");
    check(ui.isFullScreen(),"full screen");
    preview->expand();
    check(!ui.isFullScreen(),"return from full screen");
    ui.resize(936,635);
    int count=0;
    for (const auto &group: {"Space","Ocean","Animals","Classics"}) {
        click(QString("group")+group);
        for (auto *b : ui.findChildren<QPushButton*>()) {
            if (!b->objectName().startsWith("scene-") || !b->isVisible()) continue;
            const auto before=preview->frame.cacheKey();
            b->click();
            waitFor([&]{return preview->frame.cacheKey()!=before;},b->objectName());
            if (b->objectName()=="scene-lionfish") capture("lionfish");
            if (b->objectName()=="scene-jupiter") capture("jupiter");
            ++count;
        }
    }
    check(count==38,"scene count "+QString::number(count));
    click("scene-moth");
    check(ui.findChild<QSlider*>("size")->value()==117,"remember edits");
    click("tabPalettes");
    auto *palette=ui.findChild<QLineEdit*>("paletteName");
    check(palette,"palette name");
    palette->setText("test");
    click("savePalette");
    waitFor([&]{return ui.isEnabled() && QFile::exists(data+"palettes.json");},"save palette");
    capture("palettes");
    QTimer::singleShot(30,[&]{
        QWidget *dialog=app.activeModalWidget();
        check(dialog,"templates dialog");
        dialog->findChild<QLineEdit*>("templateName")->setText("test scene");
        dialog->findChild<QPushButton*>("saveTemplate")->click();
    });
    click("templates");
    waitFor([&]{return ui.isEnabled() && !QDir(data+"templates").entryList(QDir::Files).isEmpty();},"save template");
    const QString png=root.path()+"/studio.png";
    auto fileAction=[&](QString key) {
        QTimer::singleShot(70,[&] {
            auto *dialog=qobject_cast<QFileDialog*>(app.activeModalWidget());
            check(dialog,"file dialog");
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
    if (!QStandardPaths::findExecutable("ffmpeg").isEmpty()) {
        fileAction("import");
        waitFor([&]{return saved()["id"]=="image";},"import");
        waitFor([&]{return ui.findChild<QPushButton*>("tabFraming")->isChecked();},"framing");
        capture("image");
    }
    click("groupClassics");
    click("scene-moth");
    auto *number=ui.findChild<QSpinBox*>("sizeValue");
    number->setFocus();
    number->findChild<QLineEdit*>()->setText("93%");
    ui.close();
    waitFor([&]{return !ui.isVisible();},"close");
    check(saved()["id"]=="moth" && saved()["size"]==93,"flush on close");
    puts("ok: 38 native scenes, editing, autostart, wallpaper, templates, palettes, export and close");
}
