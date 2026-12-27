#pragma once
#include "../../tests/slider-value.h"
#include <QSslSocket>
// Exercise the installed binary and its image plugins, in a temporary profile.
void smokeTest(Studio &ui,PortableSession &profile,const QString &dir) {
    const auto check=[](bool ok,const char *label) {
        if (!ok) throw std::runtime_error(label);
    };
    const auto wait=[&](auto done,const char *label) {
        QElapsedTimer clock;
        clock.start();
        while (!done() && clock.elapsed()<20000) {
            QCoreApplication::processEvents(QEventLoop::AllEvents,20);
            QThread::msleep(5);
        }
        check(done(),label);
    };
    wait([&]{return ui.isVisible() && !ui.preview->frame.isNull();},"No studio preview.");
    check(ui.choices.size()==47 && ui.scene["id"]=="hamster" && studio_enabled(),"Initial studio state.");
    check(QSslSocket::supportsSsl(),"Missing system TLS support for updates.");
    ui.pause->click();
    ui.crop->click();
    wait([&]{return ui.preview->oneToOne;},"Preview crop.");
    ui.findChild<QPushButton *>("tabImage")->click();
    auto *scale=ui.findChild<QSlider *>("size");
    check(scale,"Size slider.");
    scale->setValue(200);
    QCoreApplication::processEvents();
    check(readableSliderValue(ui),"Slider value is clipped or unreadable.");
    scale->setValue(117);
    studio_toggle();
    check(!studio_enabled() && studio_settings()->scale==117,"Wallpaper toggle and slider commit.");
    ui.change({{"save","Hamster"}});
    for (auto format: {"png","jpeg","webp"}) {
        const auto path=dir+"/test."+format;
        check(ui.preview->frame.save(path,format),"Missing image encoder.");
        const auto previous=ui.state.value("imageKey");
        ui.change({},{},path);
        check(ui.scene["id"]=="image" && ui.state["hasSourceColors"].toBool() &&
              ui.state.value("imageKey")!=previous,"Image import.");
    }
    const auto key=ui.preview->frame.cacheKey();
    wait([&]{return ui.preview->frame.cacheKey()!=key;},"Photo preview.");
    ui.change({{"load","Hamster"}});
    check(ui.scene["id"]=="hamster" && studio_settings()->scale==117,"Template restore.");
    ui.change({{"remove","Hamster"}});
    int coat=-1;
    for (int i=0;i<wall_items();i++) {
        const auto item=wall_item(studio_settings(),i);
        if (QByteArray(item.label)=="Winter") coat=i;
    }
    studio_select(coat);
    check(studio_settings()->coat==1 && ui.scene["ink"]==profile.models.coat(1)["ink"],"Menu to studio.");
    studio_toggle();
    check(studio_enabled() && ui.enabled->isChecked(),"Reattach desktop.");
    auto result=std::make_shared<QSize>();
    ui.bridge.send({{"op","export"},{"scene",ui.scene},{"time",ui.shownTime},{"width",3840}},
        [result](const Json &,const QByteArray &png){ *result=QImage::fromData(png,"PNG").size(); });
    wait([&]{return ui.bridge.idle();},"4K export timed out.");
    check(*result==QSize(3840,2160),"4K export.");
    check(ui.close(),"Close studio.");
    QElapsedTimer hidden;
    hidden.start();
    wait([&]{return hidden.elapsed()>=1200;},"Hidden studio.");
    check(!ui.isVisible() && host_check(),"Wallpaper after close.");
    studio_open();
    check(ui.isVisible() && ui.isEnabled(),"Reopen studio.");
    puts("ok: editor, preview, menu, image plugins, template, 4K PNG and native wallpaper");
}
