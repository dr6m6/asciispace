#pragma once
#include <QtWidgets>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QVersionNumber>

namespace Updates {
const QString repo="https://github.com/dr6m6/asciispace";
const QString latest="https://api.github.com/repos/dr6m6/asciispace/releases/latest";

struct Target {
    QString suffix, instructions;
};

inline Target target() {
#ifdef Q_OS_WIN
    return {"windows-x64.msi","Quit asciispace, then open the Windows installer. It updates your Start menu copy."};
#elif defined(Q_OS_MACOS)
    return {"macos-universal.dmg","Quit asciispace, open the disk image and replace asciispace in Applications."};
#else
    const auto path=QCoreApplication::applicationFilePath();
    if (path.startsWith(QStringLiteral("/nix/store/")))
        return {{},"Update your Nix input or run nix run --refresh github:dr6m6/asciispace."};
    if (path=="/usr/lib/asciispace/desktop/asciispace-studio") {
        if (QFileInfo::exists("/var/lib/dpkg/info/asciispace.list"))
            return {"linux-amd64.deb","Turn off the wallpaper, close the studio and open the new package in your software installer."};
        return {{},"Update asciispace with your distribution’s package manager."};
    }
    if (QFileInfo::exists(QCoreApplication::applicationDirPath()+"/../../../share/doc/asciispace/requirements.txt"))
        return {"linux-x86_64.tar.gz","Turn off the wallpaper and close the studio. Extract the new archive and run bin/asciispace."};
    return {{},"Update the original checkout and run make studio. For a managed installation, use your package manager."};
#endif
}

struct Result {
    QString version;
    bool newer=false;
    QUrl download;
};

// Accept a stable tag and the exact asset for this installation. Never open
// a URL supplied by the release description, a mirror or a redirect.
inline Result inspect(const QJsonObject &release,const QString &installed,const QString &suffix) {
    const QString tag=release["tag_name"].toString();
    static const QRegularExpression stable(R"(\Av(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\z)");
    if (!stable.match(tag).hasMatch() || release["prerelease"].toBool(true) || release["draft"].toBool(true))
        return {};
    Result result;
    result.version=tag.mid(1);
    result.newer=QVersionNumber::fromString(result.version)>QVersionNumber::fromString(installed);
    if (!result.newer || suffix.isEmpty()) return result;
    const auto name="asciispace-"+result.version+"-"+suffix;
    const auto url=repo+"/releases/download/"+tag+"/"+name;
    for (const auto &item:release["assets"].toArray()) {
        const auto asset=item.toObject();
        if (asset["name"]==name && asset["state"]=="uploaded" && asset["size"].toDouble()>0 &&
            asset["browser_download_url"]==url) result.download=QUrl(url);
    }
    return result;
}

inline void check(QWidget *parent) {
    if (QApplication::activeModalWidget()) return;
    auto *dialog=new QDialog(parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle("Studio updates");
    dialog->setMinimumWidth(440);
    auto *layout=new QVBoxLayout(dialog);
    layout->setContentsMargins(22,20,22,18);
    layout->setSpacing(14);
    const auto current=QCoreApplication::applicationVersion();
    auto *title=new QLabel("asciispace  "+current);
    title->setObjectName("subject");
    layout->addWidget(title);
    auto *status=new QLabel("Checking GitHub for updates…");
    status->setTextFormat(Qt::PlainText);
    status->setWordWrap(true);
    status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(status);
    auto *actions=new QHBoxLayout;
    layout->addLayout(actions);
    auto *notes=new QPushButton("Releases");
    auto *close=new QPushButton("Close");
    actions->addWidget(notes);
    actions->addStretch();
    actions->addWidget(close);
    close->setDefault(true);
    QObject::connect(close,&QPushButton::clicked,dialog,&QDialog::reject);
    const auto open=[status](const QUrl &url) {
        if (!QDesktopServices::openUrl(url)) status->setText("Open this link in your browser\n"+url.toString());
    };
    QObject::connect(notes,&QPushButton::clicked,dialog,[open]{open(QUrl(repo+"/releases"));});
    // One user-initiated HTTPS request. The browser handles downloads so
    // normal OS quarantine and installer checks still apply.
    auto *network=new QNetworkAccessManager(dialog);
    QNetworkRequest request{QUrl(latest)};
    request.setRawHeader("Accept","application/vnd.github+json");
    request.setRawHeader("User-Agent","asciispace/"+current.toUtf8());
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(12000);
    auto *reply=network->get(request);
    constexpr int limit=1024*1024;
    reply->setReadBufferSize(limit+1);
    QObject::connect(reply,&QIODevice::readyRead,reply,[reply] {
        if (reply->bytesAvailable()>limit) reply->abort();
    });
    QTimer::singleShot(15000,reply,[reply]{if (reply->isRunning()) reply->abort();});
    QObject::connect(reply,&QNetworkReply::finished,dialog,[=] {
        reply->deleteLater();
        const auto platform=target();
        Result result;
        if (reply->error()==QNetworkReply::NoError &&
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()==200 && reply->bytesAvailable()<=limit)
            result=inspect(QJsonDocument::fromJson(reply->readAll()).object(),current,platform.suffix);
        if (result.version.isEmpty()) {
            status->setText("Could not check for updates. Try again later or open Releases.");
        } else if (!result.newer) {
            status->setText("You’re up to date. The latest release is "+result.version+".");
        } else {
            const auto update="Version "+result.version+" is available.\n\n";
            if (!platform.suffix.isEmpty() && result.download.isEmpty()) {
                status->setText(update+"The package for this system is not available yet. Check Releases later.");
                return;
            }
            status->setText(update+platform.instructions);
            if (!result.download.isEmpty()) {
                auto *download=new QPushButton("Download "+result.version);
                download->setProperty("primary",true);
                actions->addWidget(download);
                QObject::connect(download,&QPushButton::clicked,dialog,[=]{open(result.download);});
            }
        }
        dialog->adjustSize();
    });
    dialog->open();
}
}
