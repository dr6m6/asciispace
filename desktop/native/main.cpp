#include "bridge.h"
#include "widgets.h"
#include "settings.h"

using Json = QJsonObject;
using Array = QJsonArray;
using Action = std::function<void()>;

static QPushButton *button(const QString &label, const QString &name, Action action) {
    auto *b = new QPushButton(label);
    b->setObjectName(name);
    b->setCursor(Qt::PointingHandCursor);
    b->setAutoDefault(false);
    QObject::connect(b, &QPushButton::clicked, b, std::move(action));
    return b;
}

static QWidget *row(QHBoxLayout *layout) {
    auto *container = new QWidget;
    layout->setContentsMargins(0,0,0,0);
    container->setLayout(layout);
    return container;
}

class Studio final : public QWidget {
    Bridge bridge;
    Json state, scene;
    QHash<QString,Json> models, memory;
    QStringList ids, groups;
    QString group;
    QMap<QString,QPushButton *> tabs, choices;
    Settings *settings = new Settings;
    Preview *preview = new Preview;
    QLabel *subject = new QLabel;
    QLabel *notice = new QLabel;
    Switch *enabled = new Switch("Wallpaper");
    Switch *login = new Switch("Start at login");
    QComboBox *resolution = new QComboBox;
    QPushButton *pause, *fit, *crop;
    QGridLayout *picker = new QGridLayout;
    QVBoxLayout *root = new QVBoxLayout(this);
    QVBoxLayout *left = new QVBoxLayout;
    QHBoxLayout *body = new QHBoxLayout;
    QList<QWidget *> chrome;
    QTimer autosave, noticeTimeout, nextFrame, poll;
    QElapsedTimer clock;
    double elapsed = 0, shownTime = 0;
    QJsonValue shownUtc;
    bool paused = false, cropped = false, pendingFrame = true, maximized = false;
    bool ready = false, busy = false, closing = false, broken = false;
    int revision = 0, writes = 0;

    void message(const QString &text, bool error = true) {
        if (error) qWarning().noquote() << text;
        notice->setText(text);
        notice->setVisible(!text.isEmpty() && !isFullScreen());
        noticeTimeout.start(error ? 9000 : 4000);
    }

    void clockStep() {
        if (!paused) elapsed += clock.restart()/1000.;
        else clock.restart();
    }

    void draw() {
        if (!ready || closing || broken || !bridge.idle() || isMinimized() ||
            !isVisible() || (paused && !pendingFrame)) return;
        clockStep();
        const auto time = elapsed;
        const int version = revision;
        pendingFrame = false;
        Json request{{"op","preview"},{"time",time},{"crop",cropped},{"scene",scene}};
        if (paused && scene["id"]=="jupiter" && shownUtc.isDouble()) request["utc"]=shownUtc;
        bridge.send(request,
            [=](const Json &result, const QByteArray &frame) {
                if (version != revision) return;
                if (result.contains("error") || frame.size()!=800*450*4+54) {
                    const auto error = result["error"].toString("Incomplete preview.");
                    if (checking) return finishCheck(error);
                    message(error);
                    nextFrame.setInterval(1800);
                    return;
                }
                // The native renderer emits a fixed top-down 32-bit BMP.
                QImage image(reinterpret_cast<const uchar *>(frame.constData()+54),
                             800,450,800*4,QImage::Format_RGB32);
                preview->frame=image.copy();
                preview->oneToOne=cropped;
                preview->update();
                shownTime=time;
                shownUtc=result["utc"];
                nextFrame.setInterval(100);
                if (checking) finishCheck({});
            });
    }
    void requestFrame() {
        pendingFrame = true;
        if (nextFrame.interval()!=100) nextFrame.setInterval(100);
        QTimer::singleShot(0,this,&Studio::draw);
    }
    void pausePreview() {
        clockStep();
        paused = !paused;
        if (paused) elapsed = shownTime;
        ++revision;
        pause->setText(paused ? "Play" : "Pause");
        pause->setToolTip(paused ? "Play preview  (Space)" : "Pause preview  (Space)");
        requestFrame();
    }
    void setCrop(bool yes) {
        cropped = yes;
        crop->setChecked(yes);
        fit->setChecked(!yes);
        ++revision;
        requestFrame();
    }
    void expand() {
        const bool full = !isFullScreen();
        for (auto *w : chrome) w->setVisible(!full);
        notice->hide();
        root->setContentsMargins(full?0:24,full?0:16,full?0:24,full?0:20);
        if (full) {
            maximized = isMaximized();
            showFullScreen();
            preview->setToolTip("Double-click or press Esc to return");
        } else {
            if (maximized) showMaximized(); else showNormal();
            preview->setToolTip("Double-click for full screen");
        }
        requestFrame();
    }

    void selectGroup(const QString &name) {
        group=name;
        for (const auto &g : groups) tabs[g]->setChecked(g==name);
        const int columns = name=="Classics" ? 6 : name=="Space" ? 3 : name=="Ocean" ? 3 : name=="Image" ? 1 : 5;
        int n=0;
        for (const auto &id : ids) {
            auto *b=choices[id];
            picker->removeWidget(b);
            const bool show=models[id]["group"].toString()==group;
            b->setVisible(show);
            b->setChecked(scene["id"].toString()==id);
            if (show) {
                picker->addWidget(b,n/columns,n%columns);
                ++n;
            }
        }
        for (int i=0;i<6;i++) picker->setColumnStretch(i,i<columns?1:0);
    }

    void initialize(const Json &init) {
        settings->configure(init);
        auto *library=new QWidget;
        auto *bar = new QHBoxLayout;
        bar->setSpacing(0);
        for (const auto &value : init["scenes"].toArray()) {
            const auto model=value.toObject();
            const auto id=model["id"].toString(), name=model["group"].toString();
            ids << id;
            models[id]=model;
            if (!tabs.contains(name)) {
                groups << name;
                auto *tab=button(name,"group"+name,[=]{ selectGroup(name); });
                tab->setProperty("tab",true);
                tab->setCheckable(true);
                bar->addWidget(tab,1);
                tabs[name]=tab;
            }
            auto *b=button(model["name"].toString(),"scene-"+id,[=] {
                if (scene["id"]==id) { choices[id]->setChecked(true); return; }
                memory[scene["id"].toString()]=scene;
                scene=memory.value(id,models[id]["defaults"].toObject());
                showScene();
                edit({});
            });
            b->setParent(library);
            b->setCheckable(true);
            b->setProperty("scene",true);
            b->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
            choices[id]=b;
        }
        auto *layout=new QVBoxLayout(library);
        layout->setContentsMargins(0,0,0,0);
        layout->setSpacing(10);
        layout->addWidget(row(bar));
        layout->addLayout(picker);
        layout->addStretch();
        picker->setSpacing(6);
        library->setFixedHeight(146);
        chrome << library;
        left->addWidget(library);
        apply(init["state"].toObject());
        ready=true;
        setEnabled(true);
        clock.start();
        nextFrame.start(100);
        poll.start(2300);
        requestFrame();
    }

    void showScene() {
        const auto model=models.value(scene["id"].toString());
        subject->setText(model["name"].toString());
        preview->setAccessibleName(subject->text()+" preview");
        selectGroup(model["group"].toString());
        settings->setScene(scene,state["palettes"].toArray(),state["backend"].toString(),
                           state["hasSourceColors"].toBool());
    }
    void switches() {
        enabled->setChecked(state["enabled"].toBool());
        login->setChecked(state["autostart"].toBool());
    }
    void apply(const Json &next) {
        const bool changed = scene!=next["scene"].toObject();
        const bool refreshSettings=changed || next["palettes"]!=state["palettes"] || next["backend"]!=state["backend"];
        const bool imported=next["hasImage"]!=state["hasImage"] || next["hasSourceColors"]!=state["hasSourceColors"];
        if (imported) memory.remove("image");
        state=next;
        scene=next["scene"].toObject();
        switches();
        tabs["Image"]->setVisible(state["hasImage"].toBool());
        if (refreshSettings || imported) showScene();
        if (changed || imported) {
            ++revision;
            requestFrame();
        }
    }

    void edit(const Json &patch) {
        for (auto it=patch.begin();it!=patch.end();++it) scene[it.key()]=it.value();
        ++revision;
        autosave.start(110);
        requestFrame();
    }
    void flush() {
        if (!autosave.isActive()) return;
        autosave.stop();
        ++writes;
        const auto saved=scene;
        bridge.send({{"op","update"},{"edit",Json{{"scene",saved}}}},
            [this,saved](const Json &r, const QByteArray &) {
                --writes;
                if (r.contains("error")) {
                    closing=false;
                    setEnabled(true);
                    message(r["error"].toString());
                    if (saved==scene) apply(state);
                } else {
                    state=r["state"].toObject();
                    if (saved==scene) switches();
                }
                closeIfDone();
            });
    }
    void refresh() {
        if (!ready || busy || broken || closing || !bridge.idle() || autosave.isActive() ||
            isMinimized() || QApplication::activeModalWidget()) return;
        int version=revision;
        bridge.send({{"op","state"}},[this,version](const Json &r,const QByteArray &){
            if (version!=revision || busy) return;
            if (r.contains("error")) message(r["error"].toString());
            else apply(r["state"].toObject());
        });
    }

    // Serialise discrete library actions after the last slider edit.
    void change(const Json &edit, const QString &success={}, const QString &path={}) {
        if (busy || broken || closing) return;
        flush();
        busy=true;
        setEnabled(false);
        ++revision;
        const Json request=path.isEmpty() ? Json{{"op","update"},{"edit",edit}} :
            Json{{"op","import"},{"path",path}};
        bridge.send(request,[=](const Json &r,const QByteArray &) {
            busy=false;
            setEnabled(true);
            if (r.contains("error")) {
                closing=false;
                message(r["error"].toString());
                switches();
                showScene();
                refresh();
            } else {
                apply(r["state"].toObject());
                if (!success.isEmpty()) message(success,false);
                if (edit["enabled"].toBool()) {
                    if (state["backend"]=="gnome") message("Enable Asciispace in GNOME Extensions.",false);
                    if (state["backend"]=="kde") message("Choose Asciispace in Desktop and Wallpaper.",false);
                }
            }
            requestFrame();
            closeIfDone();
        });
    }

    void importPicture() {
        const auto path=QFileDialog::getOpenFileName(this,"Choose image",
            QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
            "Images (*.png *.jpg *.jpeg *.webp *.PNG *.JPG *.JPEG *.WEBP)");
        if (!path.isEmpty()) change({},"Image imported",path);
    }

    void savePng() {
        finishInput();
        // Freeze the export pose before the file chooser runs its event loop.
        const int width=resolution->currentData().toInt();
        Json request{{"op","export"},{"scene",scene},{"time",shownTime},{"width",width}};
        if (scene["id"]=="jupiter" && shownUtc.isDouble()) request["utc"]=shownUtc;
        QFileDialog dialog(this,"Save PNG",QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
                          "PNG image (*.png)");
        dialog.setAcceptMode(QFileDialog::AcceptSave);
        dialog.setDefaultSuffix("png");
        dialog.selectFile("asciispace-"+scene["id"].toString()+"-"+QString::number(width)+".png");
        if (!dialog.exec()) return;
        const auto path=dialog.selectedFiles().first();
        busy=true;
        setEnabled(false);
        flush();
        bridge.send(request,
            [this,path](const Json &r, const QByteArray &png) {
                busy=false;
                setEnabled(true);
                QSaveFile file(path);
                if (r.contains("error")) message(r["error"].toString());
                else if (!png.startsWith("\x89PNG")) message("Could not encode the image.");
                else if (!file.open(QIODevice::WriteOnly) || file.write(png)!=png.size() || !file.commit())
                    message(file.errorString());
                else message("Saved " + QFileInfo(path).fileName(),false);
                closeIfDone();
            });
    }

    void templates() {
        QDialog dialog(this);
        dialog.setWindowTitle("Templates");
        dialog.resize(420,360);
        auto *layout=new QVBoxLayout(&dialog);
        auto *line=new QHBoxLayout;
        auto *name=new QLineEdit;
        name->setObjectName("templateName");
        name->setPlaceholderText("Name this scene");
        line->addWidget(name,1);
        auto *list=new QListWidget;
        list->setObjectName("templateList");
        for (const auto &value : state["templates"].toArray()) list->addItem(value.toString());
        auto confirm=[&](const QString &verb,const QString &label) {
            QMessageBox box(QMessageBox::Question,verb+" template",{},
                            QMessageBox::Yes|QMessageBox::Cancel,&dialog);
            box.setTextFormat(Qt::PlainText);
            box.setText(verb+" “"+label+"”?");
            box.setDefaultButton(QMessageBox::Cancel);
            return box.exec()==QMessageBox::Yes;
        };
        auto *save=button("Save","saveTemplate",[&] {
            auto label=name->text().trimmed();
            if (label.isEmpty() || (state["templates"].toArray().contains(label) && !confirm("Replace",label))) return;
            dialog.accept();
            change({{"save",label}},"Saved “"+label+"”");
        });
        save->setEnabled(false);
        connect(name,&QLineEdit::textChanged,&dialog,[=](const QString &s){
            save->setEnabled(!s.trimmed().isEmpty() && s.trimmed().toUcs4().size()<=40);
        });
        connect(name,&QLineEdit::returnPressed,save,&QPushButton::click);
        line->addWidget(save);
        layout->addLayout(line);
        auto *hint=new QLabel("Templates include colors, motion and any imported image.");
        hint->setProperty("muted",true);
        hint->setWordWrap(true);
        layout->addWidget(hint);
        layout->addWidget(list,1);
        auto *actions=new QHBoxLayout;
        auto *remove=button("Delete","deleteTemplate",[&] {
            if (!list->currentItem()) return;
            const auto label=list->currentItem()->text();
            if (!confirm("Delete",label)) return;
            dialog.accept();
            change({{"remove",label}},"Deleted “"+label+"”");
        });
        auto *load=button("Load","loadTemplate",[&] {
            if (!list->currentItem()) return;
            const auto label=list->currentItem()->text();
            dialog.accept();
            change({{"load",label}},"Loaded “"+label+"”");
        });
        remove->setEnabled(false);
        load->setEnabled(false);
        connect(list,&QListWidget::currentRowChanged,&dialog,[=](int n){
            remove->setEnabled(n>=0);
            load->setEnabled(n>=0);
        });
        connect(list,&QListWidget::itemActivated,load,&QPushButton::click);
        actions->addWidget(remove);
        actions->addStretch();
        actions->addWidget(button("Close","closeTemplates",[&]{dialog.reject();}));
        actions->addWidget(load);
        layout->addLayout(actions);
        dialog.exec();
    }

    void build() {
        setObjectName("studio");
        setWindowTitle("asciispace");
        setWindowIcon(pixelIcon());
        root->setContentsMargins(24,16,24,20);
        root->setSpacing(14);
        left->setSpacing(12);
        body->setSpacing(24);
        auto *header=new QHBoxLayout;
        header->setSpacing(14);
        auto *logo=new QLabel;
        logo->setPixmap(windowIcon().pixmap(32,32));
        header->addWidget(logo);
        auto *brand=new QLabel("asciispace");
        brand->setObjectName("brand");
        header->addWidget(brand);
        header->addStretch();
        header->addWidget(button("Templates","templates",[this]{templates();}));
        login->setObjectName("autostart");
        enabled->setObjectName("wallpaper");
        connect(enabled,&QCheckBox::clicked,this,[this](bool on){ change({{"enabled",on}}); });
        connect(login,&QCheckBox::clicked,this,[this](bool on){ change({{"autostart",on}}); });
        header->addWidget(login);
        header->addWidget(enabled);
        auto *divider=new QFrame;
        divider->setFixedHeight(1);
        divider->setProperty("separator",true);
        chrome << row(header) << divider;
        root->addWidget(chrome.first());
        root->addWidget(divider);
        notice->setObjectName("notice");
        notice->setTextFormat(Qt::PlainText);
        notice->setWordWrap(true);
        notice->hide();
        root->addWidget(notice);
        root->addLayout(body,1);
        body->addLayout(left,5);
        auto *strip=new QHBoxLayout;
        subject->setObjectName("subject");
        strip->addWidget(subject);
        strip->addStretch();
        strip->setSpacing(6);
        pause=button("Pause","pause",[this]{pausePreview();});
        pause->setToolTip("Pause preview  (Space)");
        fit=button("Fit","fit",[this]{setCrop(false);});
        crop=button("100%","crop",[this]{setCrop(true);});
        fit->setCheckable(true);
        crop->setCheckable(true);
        fit->setChecked(true);
        auto *full=button("Full screen","expand",[this]{expand();});
        full->setToolTip("Full screen  (F11)");
        for (auto *b : {pause,fit,crop,full}) {
            b->setProperty("tool",true);
            strip->addWidget(b);
        }
        chrome << row(strip);
        left->addWidget(chrome.last());
        preview->expand=[this]{expand();};
        left->addWidget(preview,1);

        auto *files=new QHBoxLayout;
        files->addWidget(button("Choose image…","import",[this]{importPicture();}));
        files->addStretch();
        resolution->setObjectName("resolution");
        resolution->addItem("1080p",1920);
        resolution->addItem("4K",3840);
        files->addWidget(resolution);
        auto *save=button("Save PNG…","savePng",[this]{savePng();});
        save->setProperty("primary",true);
        files->addWidget(save);
        chrome << row(files);
        left->addWidget(chrome.last());
        settings->setMinimumWidth(350);
        settings->setMaximumWidth(470);
        settings->edited=[this](Json patch){edit(patch);};
        settings->palettesEdited=[this](Array items){change({{"palettes",items}});};
        auto *rule=new QFrame;
        rule->setFixedWidth(1);
        rule->setProperty("separator",true);
        body->addWidget(rule);
        body->addWidget(settings,3);
        chrome << rule << settings;
        setMinimumSize(902,565);
        const auto area=screen()->availableGeometry().size();
        resize(QSize(1160,780).boundedTo(area-QSize(48,72)));
        new QShortcut(QKeySequence::Open,this,[this]{importPicture();});
        new QShortcut(QKeySequence::Save,this,[this]{savePng();});
        new QShortcut(QKeySequence("Ctrl+T"),this,[this]{templates();});
        new QShortcut(QKeySequence(Qt::Key_F11),this,[this]{expand();});
    }

    void closeIfDone() {
        if (closing && !writes && !busy) QTimer::singleShot(0,this,&QWidget::close);
    }
    void finishInput() {
        if (auto *number=qobject_cast<QAbstractSpinBox *>(focusWidget())) number->interpretText();
    }
    void closeEvent(QCloseEvent *event) override {
        if (!broken) {
            finishInput();
            flush();
        }
        if (!broken && (writes || busy)) {
            closing=true;
            setEnabled(false);
            event->ignore();
            return;
        }
        closing=true;
        event->accept();
    }
    void keyPressEvent(QKeyEvent *event) override {
        if (event->key()==Qt::Key_Escape && isFullScreen()) expand();
        else if (event->key()==Qt::Key_Space) pausePreview();
        else QWidget::keyPressEvent(event);
    }
    void changeEvent(QEvent *event) override {
        QWidget::changeEvent(event);
        if (event->type()==QEvent::ActivationChange && isActiveWindow()) {
            refresh();
            requestFrame();
        }
    }

    bool checking;
    void finishCheck(const QString &error) {
        if (error.isEmpty()) qInfo("ok: native studio rendered a preview");
        else qWarning().noquote() << error;
        QCoreApplication::exit(error.isEmpty()?0:1);
    }

public:
    Studio(const QString &node,const QString &script,bool check=false) : checking(check) {
        build();
        setEnabled(false);
        noticeTimeout.setSingleShot(true);
        connect(&noticeTimeout,&QTimer::timeout,notice,&QWidget::hide);
        connect(&autosave,&QTimer::timeout,this,&Studio::flush);
        connect(&nextFrame,&QTimer::timeout,this,&Studio::draw);
        connect(&poll,&QTimer::timeout,this,&Studio::refresh);
        bridge.failed=[this](const QString &error) {
            broken=true;
            setEnabled(false);
            if (checking) return finishCheck(error);
            if (isFullScreen()) expand();
            message(error);
            noticeTimeout.stop();
        };
        bridge.start(node,script);
        bridge.send({{"op","init"}},[this](const Json &reply,const QByteArray &){
            if (!reply.contains("state")) bridge.failed(reply["error"].toString("Missing scene data."));
            else initialize(reply);
        });
        if (checking) QTimer::singleShot(12000,this,[this]{finishCheck("Preview timed out.");});
    }
};

static void configureApp(QApplication &app) {
    app.setApplicationName("asciispace");
    app.setDesktopFileName("asciispace");
    app.setStyle("Fusion");
    QPalette theme;
    theme.setColor(QPalette::Window,QColor("#101013"));
    theme.setColor(QPalette::Base,QColor("#17171c"));
    theme.setColor(QPalette::Button,QColor("#26262c"));
    theme.setColor(QPalette::Highlight,QColor("#644987"));
    for (auto role : {QPalette::Text,QPalette::WindowText,QPalette::ButtonText,QPalette::HighlightedText})
        theme.setColor(role,QColor("#efedf3"));
    app.setPalette(theme);
    QFont font=QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    font.setPixelSize(14);
    app.setFont(font);
    app.setStyleSheet(studioStyle());
}

#ifndef ASCIISPACE_STUDIO_TEST
int main(int argc,char **argv) {
    QApplication app(argc,argv);
    configureApp(app);
    if (argc!=3 && !(argc==4 && QString::fromLocal8Bit(argv[3])=="--check")) {
        qWarning("Launch the studio with asciispace.");
        return 2;
    }
    Studio studio(QString::fromLocal8Bit(argv[1]),QString::fromLocal8Bit(argv[2]),argc==4);
    studio.show();
    return app.exec();
}
#endif
