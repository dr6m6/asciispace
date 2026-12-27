#pragma once
#include <clocale>
#include <memory>

static PortableSession *session;
static Studio *editor;

const WallSettings *studio_settings() {
    static const WallSettings initial=wall_defaults();
    return session ? &session->menu : &initial;
}
int studio_enabled() { return session && session->enabled; }
void studio_open() { if (editor) editor->reopen(); }
void studio_updates() {
    if (!editor || QApplication::activeModalWidget()) return;
    editor->reopen();
    Updates::check(editor);
}
void studio_select(int index) { if (editor) editor->menuAction(*session,index); }
void studio_toggle() { if (editor) editor->menuSwitch("enabled",!studio_enabled()); }
void studio_login() { if (editor) editor->menuSwitch("autostart",host_autostart(-1)==0); }
void studio_error(const char *error) {
    if (editor) editor->report(QString::fromUtf8(error));
    else qWarning("%s",error);
}
void studio_quit() {
    if (editor) editor->quitAfterSaving();
    else QCoreApplication::quit();
}

#include "smoke.h"

#ifdef Q_OS_MACOS
// This LSUIElement has a fixed bundle icon and no Dock tile. Qt 6.11.3's
// Cocoa integration still probes the generic app icon on first focus.
// On macOS 26 that synchronous IconServices request can stall the GUI.
// The integration owns the platform keyboard. Disconnect only its icon
// update, leaving Qt's other focus listeners and the system service alone.
static void keepBundleIcon(QApplication &app) {
    if (QOperatingSystemVersion::current().majorVersion()<26) return;
    for (auto *device: QInputDevice::devices()) {
        auto *owner=device->parent();
        if (device->type()==QInputDevice::DeviceType::Keyboard &&
            owner && owner->inherits("QCocoaIntegration")) {
            QObject::disconnect(&app,&QGuiApplication::focusWindowChanged,owner,nullptr);
            return;
        }
    }
}
#endif

int main(int argc,char **argv) {
    QApplication app(argc,argv);
#ifdef Q_OS_MACOS
    keepBundleIcon(app);
#endif
    std::setlocale(LC_NUMERIC,"C");
    configureApp(app);
    app.setQuitOnLastWindowClosed(false);
    const bool smoke=app.arguments().contains("--smoke");
    const bool background=app.arguments().contains("--background");
    std::unique_ptr<QTemporaryDir> temp;
    std::unique_ptr<QLockFile> lock;
    std::unique_ptr<PortableSession> profile;
    std::unique_ptr<Studio> window;
    QTimer::singleShot(0,&app,[&]{
        try {
            int started=host_start(smoke);
            if (!started) return QCoreApplication::quit();
            if (started<0) throw std::runtime_error("Cannot start the desktop menu.");
            if (smoke) temp=std::make_unique<QTemporaryDir>();
            const auto dir=smoke ? temp->path() : QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
            if (dir.isEmpty() || !QDir().mkpath(dir)) throw std::runtime_error("No writable studio folder.");
            lock=std::make_unique<QLockFile>(dir+"/studio.lock");
            lock->setStaleLockTime(0);
            if (!lock->tryLock()) throw std::runtime_error("Cannot lock the studio folder. Is another copy running?");
            profile=std::make_unique<PortableSession>(dir);
            session=profile.get();
            const bool intact=session->open(smoke ? wall_defaults() : host_preferences(),true);
            const bool attached=session->activate();
            window=std::make_unique<Studio>(*session);
            editor=window.get();
            if (!intact) editor->report("The saved picture is missing or damaged. Choose the original image again.");
            else if (!attached) editor->report("Cannot attach to the desktop. Turn the wallpaper on to retry.");
            else if (smoke || (!background && !host_at_login())) studio_open();
            if (smoke) {
                smokeTest(*editor,*session,dir);
                if (!editor->close()) throw std::runtime_error("Closing the studio failed.");
                QTimer::singleShot(5000,&app,[]{
                    fprintf(stderr,"Tray quit timed out.\n");
                    QCoreApplication::exit(1);
                });
                studio_quit();
            }
        } catch (const std::exception &error) {
            fprintf(stderr,"Studio error: %s\n",error.what());
            if (!smoke) QMessageBox::critical(nullptr,"asciispace",QString::fromUtf8(error.what()));
            QCoreApplication::exit(1);
        }
    });
    QObject::connect(&app,&QCoreApplication::aboutToQuit,&app,[]{
        if (editor) editor->close();
        host_finish();
        editor=nullptr;
        session=nullptr;
    });
    return app.exec();
}
