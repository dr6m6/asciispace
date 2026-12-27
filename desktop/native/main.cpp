#ifdef ASCIISPACE_PORTABLE
#include "../portable/bridge.h"
#else
#include "bridge.h"
#endif
#include "widgets.h"
#include "settings.h"
#include "updates.h"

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
    Json nature, architecture;
    QPushButton *gust=nullptr;
    double gustAt=-10;
    QMap<QString,QPushButton *> tabs, choices;
    Settings *settings = new Settings;
    QWidget *viewer = new QWidget;
    Preview *preview = new Preview;
    QLabel *subject = new QLabel;
    QLabel *notice = new QLabel;
    QLabel *status = new QLabel;
    Switch *enabled = new Switch("Off");
    Switch *login = new Switch("Start at login");
    QComboBox *resolution = new Selector;
    QPushButton *pause, *fit, *crop;
    QMap<QString,QVBoxLayout *> collections;
    QVBoxLayout *root = new QVBoxLayout(this);
    QVBoxLayout *left = new QVBoxLayout;
    QHBoxLayout *body = new QHBoxLayout;
    QList<QWidget *> chrome;
    QTimer autosave, noticeTimeout, nextFrame, poll;
    QElapsedTimer clock;
    double elapsed = 0, shownTime = 0;
    QJsonValue shownUtc;
    bool paused = false, cropped = false, pendingFrame = true, maximized = false;
    bool ready = false, busy = false, closing = false, broken = false, saveFailed = false;
    int revision = 0, writes = 0;

    void clearStatus() {
        status->clear();
        status->setToolTip({});
    }

    void message(const QString &text, bool error = true) {
        notice->hide();
        if (error) {
            clearStatus();
            qWarning().noquote() << text;
            notice->setText(text);
            notice->setVisible(!text.isEmpty() && !isFullScreen());
        } else {
            status->setToolTip(text.toHtmlEscaped());
            status->setText(status->fontMetrics().elidedText(text,Qt::ElideRight,status->width()));
        }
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
        if (scene.contains("wind") && gustAt>=0) request["gust"]=gustAt;
        if (paused && scene["id"]=="jupiter" && shownUtc.isDouble()) request["utc"]=shownUtc;
        bridge.send(request,
            [=](const Json &result, const QByteArray &frame) {
                if (version != revision) return;
                if (result.contains("error") || frame.size()!=800*450*4+Bridge::previewOffset) {
                    const auto error = result["error"].toString("Incomplete preview.");
                    if (checking) return finishCheck(error);
                    message(error);
                    nextFrame.setInterval(1800);
                    return;
                }
                QImage image(reinterpret_cast<const uchar *>(frame.constData()+Bridge::previewOffset),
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
        pause->setIcon(glyph(paused ? Glyph::Play : Glyph::Pause));
        pause->setAccessibleName(paused ? "Play preview" : "Pause preview");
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
    // In a tall tile the preview can span both columns and still leave room
    // for the scene picker and image controls underneath.
    void placePreview(bool above) {
        if (above==(root->indexOf(viewer)>=0)) return;
        if (above) root->insertWidget(root->count()-1,viewer);
        else left->insertWidget(0,viewer);
    }
    void resizeEvent(QResizeEvent *event) override {
        QWidget::resizeEvent(event);
        if (!isFullScreen())
            placePreview(height()>=440+preview->heightForWidth(width()-inset.left()-inset.right()));
    }
    void expand() {
        const bool full = !isFullScreen();
        if (full) placePreview(false);
        for (auto *w : chrome) w->setVisible(!full);
        notice->hide();
        root->setContentsMargins(full ? QMargins() : inset);
        left->setStretchFactor(viewer,full ? 1 : 0);
        left->setStretch(left->count()-1,full ? 0 : 1);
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

    static QString collection(const Json &model) {
        // Keep the imported picture one click away without a one-item category.
        return model["id"]=="image" ? "Classics" : model["group"].toString();
    }

    void rememberCollection() {
        if (scene.contains("wind"))
            for (auto key: {"wind","fireflies","interact"}) nature[key]=scene[key];
        if (scene.contains("timeOfDay"))
            for (auto key: {"timeOfDay","dayCycle","birds"}) architecture[key]=scene[key];
    }
    Json recall(const Json &defaults) {
        rememberCollection();
        memory[scene["id"].toString()]=scene;
        auto next=memory.value(defaults["id"].toString(),defaults);
        if (next.contains("wind"))
            for (auto it=nature.constBegin();it!=nature.constEnd();++it) next[it.key()]=it.value();
        if (next.contains("timeOfDay"))
            for (auto it=architecture.constBegin();it!=architecture.constEnd();++it) next[it.key()]=it.value();
        return next;
    }

    void selectGroup(const QString &name) {
        for (auto it=tabs.cbegin();it!=tabs.cend();++it) {
            it.value()->setChecked(it.key()==name);
            collections[it.key()]->parentWidget()->setVisible(it.key()==name);
        }
        for (auto it=choices.cbegin();it!=choices.cend();++it)
            it.value()->setChecked(scene["id"]==it.key());
    }

    void initialize(const Json &init) {
        settings->configure(init);
        auto *library=new QWidget;
        auto *bar = new QHBoxLayout;
        bar->setSpacing(5);
        auto *layout=new QVBoxLayout(library);
        layout->setContentsMargins(0,0,0,0);
        layout->setSpacing(4);
        layout->addWidget(row(bar));
        QHash<QString,QHBoxLayout *> lines;
        for (const auto &value : init["scenes"].toArray()) {
            const auto model=value.toObject();
            const auto id=model["id"].toString(), name=collection(model);
            models[id]=model;
            if (!tabs.contains(name)) {
                auto *tab=button(name=="Architecture"?"Arch.":name,"group"+name,[=]{ selectGroup(name); });
                tab->setToolTip(name);
                tab->setAccessibleName(name);
                tab->setProperty("tab",true);
                tab->setCheckable(true);
                bar->addWidget(tab);
                tabs[name]=tab;
                auto *page=new QWidget;
                auto *rows=new QVBoxLayout(page);
                rows->setContentsMargins(0,0,0,0);
                rows->setSpacing(5);
                layout->addWidget(page);
                collections[name]=rows;
            }
            auto *b=button(model["name"].toString(),"scene-"+id,[=] {
                if (scene["id"]==id) { choices[id]->setChecked(true); return; }
                scene=recall(models[id]["defaults"].toObject());
                showScene();
                edit({});
            });
            auto *&line=lines[name];
            if (!line || line->count()==(name=="Classics" ? 5 : 3)) {
                line=new QHBoxLayout;
                line->setSpacing(5);
                collections[name]->addLayout(line);
            }
            line->addWidget(b,1);
            b->setCheckable(true);
            b->setProperty("scene",true);
            b->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
            choices[id]=b;
        }
        chrome << library;
        left->addWidget(library);
        left->addStretch(1);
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
        if (subject->text()!=model["name"].toString()) gustAt=-10;
        subject->setText(model["name"].toString());
        gust->setVisible(scene.contains("wind"));
        gust->setEnabled(scene["motion"].toBool());
        preview->setAccessibleName(subject->text()+" preview");
        selectGroup(collection(model));
        settings->setScene(scene,state["palettes"].toArray(),state["backend"].toString(),
                           state["hasSourceColors"].toBool());
    }
    void switches() {
        enabled->setChecked(state["enabled"].toBool());
        enabled->setText(enabled->isChecked() ? "On" : "Off");
        login->setChecked(state["autostart"].toBool());
        login->setEnabled(state["autostartAvailable"].toBool(true));
    }
    void apply(const Json &next) {
        if (state["enabled"]!=next["enabled"]) clearStatus();
        const bool changed = scene!=next["scene"].toObject();
        const bool refreshSettings=changed || next["palettes"]!=state["palettes"] || next["backend"]!=state["backend"];
        const bool imported=next["hasImage"]!=state["hasImage"] || next["hasSourceColors"]!=state["hasSourceColors"]
                            || next["imageKey"]!=state.value("imageKey");
        if (imported) memory.remove("image");
        if (changed) rememberCollection();
        state=next;
        scene=next["scene"].toObject();
        switches();
        choices["image"]->setVisible(state["hasImage"].toBool());
        if (refreshSettings || imported) showScene();
        if (changed || imported) {
            ++revision;
            requestFrame();
        }
    }

    void edit(const Json &patch) {
        for (auto it=patch.begin();it!=patch.end();++it) scene[it.key()]=it.value();
        if (patch.contains("motion")) gust->setEnabled(scene["motion"].toBool());
        if (patch.contains("motionSpeed") || patch.contains("motion")) gustAt=-10;
        ++revision;
        autosave.start(110);
        requestFrame();
    }
    bool flush() {
        if (!autosave.isActive() && !saveFailed) return true;
        autosave.stop();
        saveFailed=false;
        ++writes;
        const auto saved=scene;
        bridge.send({{"op","update"},{"edit",Json{{"scene",saved}}}},
            [this,saved](const Json &r, const QByteArray &) {
                --writes;
                if (r.contains("error")) {
                    closing=false;
                    setEnabled(true);
                    message(r["error"].toString());
#ifdef ASCIISPACE_PORTABLE
                    // This controller replies synchronously. Keep the edit
                    // visible and retry on the next change or close.
                    saveFailed=true;
                    quitting=false;
#else
                    if (saved==scene) apply(state);
#endif
                } else {
                    state=r["state"].toObject();
                    if (saved==scene) switches();
                }
                closeIfDone();
            });
        return !saveFailed;
    }
    void refresh() {
        if (!ready || busy || broken || closing || saveFailed || !bridge.idle() || autosave.isActive() ||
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
        if (!flush()) { switches(); return; }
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
        if (scene.contains("wind") && gustAt>=0) request["gust"]=gustAt;
        if (scene["id"]=="jupiter" && shownUtc.isDouble()) request["utc"]=shownUtc;
        QFileDialog dialog(this,"Save PNG",QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
                          "PNG image (*.png)");
        dialog.setAcceptMode(QFileDialog::AcceptSave);
        dialog.setDefaultSuffix("png");
        dialog.selectFile("asciispace-"+scene["id"].toString()+"-"+QString::number(width)+".png");
        if (!dialog.exec()) return;
        const auto path=dialog.selectedFiles().first();
        flush();
        busy=true;
        setEnabled(false);
        bridge.send(request,
            [this,path](const Json &r, const QByteArray &png) {
                busy=false;
                setEnabled(true);
                QSaveFile file(path);
                QString error;
                if (r.contains("error")) error=r["error"].toString();
                else if (!png.startsWith("\x89PNG")) error="Could not encode the image.";
                else if (!file.open(QIODevice::WriteOnly) || file.write(png)!=png.size() || !file.commit())
                    error=file.errorString();
                if (!error.isEmpty()) {
                    closing=false;
#ifdef ASCIISPACE_PORTABLE
                    quitting=false;
#endif
                    message(error);
                } else message("Saved " + QFileInfo(path).fileName(),false);
                closeIfDone();
            });
    }

    void templates() {
        QDialog dialog(this);
        dialog.setWindowTitle("Templates");
        dialog.resize(420,360);
        auto *layout=new QVBoxLayout(&dialog);
        layout->setContentsMargins(14,14,14,14);
        layout->setSpacing(12);
        auto *line=new QHBoxLayout;
        auto *name=new QLineEdit;
        name->setObjectName("templateName");
        name->setPlaceholderText("Name this scene");
        line->addWidget(name,1);
        auto *list=new QListWidget;
        list->setObjectName("templateList");
        if (state["templates"].toArray().isEmpty()) {
            auto *empty=new QLabel("No templates yet");
            empty->setProperty("muted",true);
            empty->setAlignment(Qt::AlignCenter);
            auto *placeholder=new QVBoxLayout(list);
            placeholder->addWidget(empty);
        }
        for (const auto &value : state["templates"].toArray()) list->addItem(value.toString());
        auto confirm=[&](const QString &verb,const QString &label) {
            QMessageBox box(QMessageBox::Question,verb+" template",{},
                            QMessageBox::Yes|QMessageBox::Cancel,&dialog);
            box.setTextFormat(Qt::PlainText);
            box.setText(verb+" “"+label+"”?");
            box.setDefaultButton(QMessageBox::Cancel);
            return box.exec()==QMessageBox::Yes;
        };
        auto *save=button("Save current","saveTemplate",[&] {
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
        save->setProperty("primary",true);
        layout->addWidget(list,1);
        auto *actions=new QHBoxLayout;
        auto *remove=button("Delete","deleteTemplate",[&] {
            if (!list->currentItem()) return;
            const auto label=list->currentItem()->text();
            if (!confirm("Delete",label)) return;
            dialog.accept();
            change({{"remove",label}},"Deleted “"+label+"”");
        });
        auto *load=button("Apply","loadTemplate",[&] {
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

    const QMargins inset{13,12,13,13};

    void build() {
        setObjectName("studio");
        setWindowTitle("asciispace");
        setWindowIcon(pixelIcon());
        root->setContentsMargins(inset);
        root->setSpacing(16);
        left->setSpacing(5);
        body->setSpacing(25);
        auto *header=new QHBoxLayout;
        header->setSpacing(12);
        auto *brand=new QLabel("asciispace");
        brand->setObjectName("brand");
        header->addWidget(brand);
        status->setProperty("muted",true);
        status->setTextFormat(Qt::PlainText);
        status->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        header->addWidget(status,1);
        auto *catalog=button("Templates","templates",[this]{templates();});
        catalog->setIcon(glyph(Glyph::Templates));
        catalog->setIconSize({14,14});
        login->setObjectName("autostart");
        enabled->setObjectName("wallpaper");
        connect(enabled,&QCheckBox::clicked,this,[this](bool on){ change({{"enabled",on}}); });
        connect(login,&QCheckBox::clicked,this,[this](bool on){ change({{"autostart",on}}); });
        enabled->setAccessibleName("Wallpaper");
        enabled->setToolTip("Wallpaper");
        for (auto *toggle : {login,enabled}) toggle->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
        auto *updates=button("Updates","updates",[this]{Updates::check(this);});
        updates->setToolTip("Check for updates on GitHub");
        header->addWidget(updates);
        header->addWidget(login);
        header->addWidget(catalog);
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
        body->addLayout(left,13);
        auto *view=new QVBoxLayout(viewer);
        view->setContentsMargins(0,0,0,0);
        view->setSpacing(5);
        left->addWidget(viewer);
        auto *strip=new QHBoxLayout;
        subject->setObjectName("subject");
        strip->addWidget(subject);
        strip->addStretch();
        strip->setSpacing(6);
        gust=button("Gust","gust",[this]{
            if (paused) pausePreview();
            clockStep();
            double phase=elapsed*scene["motionSpeed"].toDouble()*.01;
            if (phase-gustAt>=3.7) gustAt=phase;
            requestFrame();
        });
        gust->setToolTip("Send a gust across the preview");
        strip->addWidget(gust);
        pause=button({},"pause",[this]{pausePreview();});
        pause->setIcon(glyph(Glyph::Pause));
        pause->setAccessibleName("Pause preview");
        pause->setToolTip("Pause preview  (Space)");
        fit=button("Fit","fit",[this]{setCrop(false);});
        crop=button("100%","crop",[this]{setCrop(true);});
        fit->setCheckable(true);
        crop->setCheckable(true);
        fit->setChecked(true);
        auto *full=button({},"expand",[this]{expand();});
        full->setIcon(glyph(Glyph::Expand));
        full->setAccessibleName("Full screen");
        full->setToolTip("Full screen  (F11)");
        for (auto *b : {pause,full}) b->setFixedWidth(29);
        for (auto *b : {fit,crop}) b->setMinimumWidth(48);
        for (auto *b : {pause,full,fit,crop}) strip->addWidget(b);
        chrome << row(strip);
        view->addWidget(chrome.last());
        preview->expand=[this]{expand();};
        view->addWidget(preview,1);

        auto *files=new QHBoxLayout;
        files->setSpacing(6);
        auto *open=button("Choose image","import",[this]{importPicture();});
        open->setProperty("secondary",true);
        open->setIcon(glyph(Glyph::Folder));
        auto *save=button("Save PNG","savePng",[this]{savePng();});
        save->setIcon(glyph(Glyph::Save));
        for (auto *b : {open,save}) {
            b->setIconSize({14,14});
            b->setProperty("large",true);
            files->addWidget(b,1);
        }
        resolution->setObjectName("resolution");
        resolution->setAccessibleName("PNG resolution");
        resolution->addItem("1080p",1920);
        resolution->addItem("4K",3840);
        files->addWidget(resolution);
        chrome << row(files);
        left->addWidget(chrome.last());
        settings->setMinimumWidth(380);
        settings->setMaximumWidth(550);
        settings->edited=[this](Json patch){edit(patch);};
        settings->palettesEdited=[this](Array items){change({{"palettes",items}});};
        body->addWidget(settings,15);
        chrome << settings;
        setMinimumSize(780,530);
        const auto area=screen()->availableGeometry().size();
        resize(QSize(828,576).boundedTo(area-QSize(48,72)));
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
            if (!flush()) {
                event->ignore();
                return;
            }
        }
        if (!broken && (writes || busy)) {
            closing=true;
            setEnabled(false);
            event->ignore();
            return;
        }
#ifdef ASCIISPACE_PORTABLE
        closing=false;
        nextFrame.stop();
        poll.stop();
        if (quitting) QTimer::singleShot(0,qApp,&QCoreApplication::quit);
#else
        closing=true;
#endif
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

#ifdef ASCIISPACE_PORTABLE
    bool quitting=false;
#endif
    bool checking;
    void finishCheck(const QString &error) {
        if (error.isEmpty()) qInfo("ok: native studio rendered a preview");
        else qWarning().noquote() << error;
        QCoreApplication::exit(error.isEmpty()?0:1);
    }

public:
#ifdef ASCIISPACE_PORTABLE
    void quitAfterSaving() {
        // A hidden window has already flushed all edits. Qt may skip
        // closeEvent entirely on a second close from the system menu.
        if (!isVisible() && !busy && !saveFailed && !autosave.isActive()) {
            QCoreApplication::quit();
            return;
        }
        const bool retry=saveFailed;
        quitting=true;
        if (!close() && retry && saveFailed && !busy &&
            QMessageBox::question(this,"Quit asciispace","Cannot save the last edit. Discard it and quit?",
                QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Discard) {
            broken=true;
            quitting=true;
            close();
        }
    }
    void reopen() {
        if (quitting) return;
        closing=false;
        if (!busy && !broken) setEnabled(true);
        if (isMinimized()) showNormal(); else show();
        raise();
        activateWindow();
        refresh();
        requestFrame();
    }
    void showEvent(QShowEvent *event) override {
        QWidget::showEvent(event);
        nextFrame.start(100);
        poll.start(2300);
    }
    void report(const QString &error) { reopen(); message(error); }
    void menuAction(PortableSession &session,int index) {
        if (!ready || busy || broken || QApplication::activeModalWidget()) return;
        finishInput();
        if (!flush()) return;
        auto &current=session.menu;
        auto next=current;
        wall_select(&next,index);
        if (next.pause!=current.pause) {
            current.pause=next.pause;
            return;
        }
        Json s=scene;
        if (next.shape!=current.shape) {
            s=recall(session.models.defaults(next.shape));
        } else if (next.coat!=current.coat) {
            auto colors=session.models.coat(next.coat);
            for (auto k: {"ink","glow","accent"}) s[k]=colors[k];
        } else if (next.scale!=current.scale) s["size"]=next.scale;
        else if (next.speed!=current.speed) s["motionSpeed"]=next.speed;
        else if (next.tracks!=current.tracks) s["tracks"]=bool(next.tracks);
        else if (next.interact!=current.interact) s["interact"]=bool(next.interact);
        else return;
        change({{"scene",s}});
    }
    void menuSwitch(const QString &key,bool on) {
        if (!QApplication::activeModalWidget()) change({{key,on}});
    }
    friend void smokeTest(Studio &,PortableSession &,const QString &);
    Studio(PortableSession &session) : bridge(session),checking(false) {
#else
    Studio(const QString &node,const QString &script,bool check=false) : checking(check) {
#endif
        build();
        setEnabled(false);
        noticeTimeout.setSingleShot(true);
        connect(&noticeTimeout,&QTimer::timeout,notice,&QWidget::hide);
        connect(&noticeTimeout,&QTimer::timeout,this,&Studio::clearStatus);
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
#ifndef ASCIISPACE_PORTABLE
        bridge.start(node,script);
#endif
        bridge.send({{"op","init"}},[this](const Json &reply,const QByteArray &){
            if (!reply.contains("state")) bridge.failed(reply["error"].toString("Missing scene data."));
            else initialize(reply);
        });
        if (checking) QTimer::singleShot(12000,this,[this]{finishCheck("Preview timed out.");});
#ifdef ASCIISPACE_PORTABLE
        nextFrame.stop();
        poll.stop();
#endif
    }
};

static void configureApp(QApplication &app) {
    app.setApplicationName("asciispace");
    app.setApplicationVersion(ASCIISPACE_VERSION);
    app.setDesktopFileName("asciispace");
    app.setStyle("Fusion");
    QPalette theme;
    for (auto role : {QPalette::Window,QPalette::Base,QPalette::HighlightedText,QPalette::ToolTipBase})
        theme.setColor(role,Qt::black);
    for (auto role : {QPalette::Text,QPalette::WindowText,QPalette::ButtonText,QPalette::Highlight,QPalette::ToolTipText})
        theme.setColor(role,Qt::white);
    theme.setColor(QPalette::Button,QColor("#1b1c1c"));
    theme.setColor(QPalette::PlaceholderText,QColor("#a0a0a0"));
    app.setPalette(theme);
    QFont font=QFontDatabase::systemFont(QFontDatabase::FixedFont);
    font.setStyleHint(QFont::Monospace);
    // Resolving a missing first family can otherwise fall back to a
    // proportional font before Qt tries the system monospace family.
    for (const QString &name : QStringList{"JetBrainsMono Nerd Font","JetBrains Mono",font.family(),"DejaVu Sans Mono"}) {
        if (QFontDatabase::hasFamily(name) && QFontDatabase::isFixedPitch(name)) {
            font.setFamily(name);
            break;
        }
    }
    font.setPixelSize(12);
    app.setFont(font);
    app.setStyleSheet(studioStyle(font));
}

#if defined(ASCIISPACE_PORTABLE) && !defined(ASCIISPACE_STUDIO_TEST)
#include "../portable/application.h"
#elif !defined(ASCIISPACE_STUDIO_TEST)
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
