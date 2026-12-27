#pragma once

#include "widgets.h"
#include <QButtonGroup>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QHash>
#include <QIcon>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QSpinBox>
#include <QStringList>
#include <QVBoxLayout>
#include <functional>

// Store the scene clock in minutes but edit it as 24-hour time.
class SceneClock : public QSpinBox {
    QString textFromValue(int n) const override {
        return QTime(n/60,n%60).toString("HH:mm");
    }
    int valueFromText(const QString &text) const override {
        const auto time=QTime::fromString(text,"HH:mm");
        return time.isValid()?time.hour()*60+time.minute():value();
    }
    QValidator::State validate(QString &text,int &) const override {
        if (QTime::fromString(text,"HH:mm").isValid()) return QValidator::Acceptable;
        return text.size()<=5?QValidator::Intermediate:QValidator::Invalid;
    }
};

class Settings : public QWidget {
public:
    std::function<void(QJsonObject)> edited;
    std::function<void(QJsonArray)> palettesEdited;

    explicit Settings(QWidget *parent=nullptr) : QWidget(parent) {
        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(0,0,0,0);
        root->setSpacing(16);
        auto *tabs = new QHBoxLayout;
        tabs->setSpacing(5);
        root->addLayout(tabs);
        auto *group = new QButtonGroup(this);
        for (const QString &name : QStringList{"Image","Motion","Scene","Framing","Seasons","Palettes"}) {
            auto *b = button(name,"tab"+name);
            b->setProperty("tab",true);
            b->setCheckable(true);
            group->addButton(b);
            tabs->addWidget(b,1);
            tabButtons.insert(name,b);
            connect(b,&QPushButton::clicked,this,[this,name] {
                if (tab!=name) {
                    tab=name;
                    rebuild();
                }
            });
        }
        scroll = new QScrollArea;
        scroll->setObjectName("settingsScroll");
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setFrameShape(QFrame::NoFrame);
        root->addWidget(scroll,1);
    }

    void configure(const QJsonObject &init) {
        models.clear();
        for (const auto &item : init.value("scenes").toArray()) {
            const auto def = item.toObject();
            models.insert(def.value("id").toString(),def);
        }
        presets=init.value("palettes").toArray();
        coats=init.value("coats").toArray();
        orbitSpeeds=init.value("orbitSpeeds").toArray();
        const auto state=init.value("state").toObject();
        setScene(state.value("scene").toObject(),state.value("palettes").toArray(),
                 state.value("backend").toString(),state.value("hasSourceColors").toBool());
    }

    void setScene(const QJsonObject &value,const QJsonArray &userPalettes,const QString &backend,bool hasSourceColors) {
        if (scene==value && custom==userPalettes && output==backend && rgb==hasSourceColors && scroll->widget()) return;
        const QString id=value.value("id").toString();
        const bool changed=id!=scene.value("id").toString();
        scene=value;
        custom=userPalettes;
        output=backend;
        rgb=hasSourceColors;
        model=models.value(id);
        const bool picture=id=="image";
        const bool hasScene=!picture && category()!="Classics";
        tabButtons["Scene"]->setVisible(hasScene);
        tabButtons["Framing"]->setVisible(picture);
        if (changed) tab=picture ? "Framing" : hasScene ? "Scene" : "Image";
        tabButtons[tab]->setChecked(true);
        rebuild(!changed);
    }

private:
    QHash<QString,QJsonObject> models;
    QHash<QString,QPushButton*> tabButtons;
    QJsonObject scene,model;
    QJsonArray custom,presets,coats,orbitSpeeds;
    QString output,tab="Image";
    bool rgb=false;
    QScrollArea *scroll;
    QVBoxLayout *body=nullptr;

    QString category() const { return model.value("group").toString(); }
    QString id() const { return scene.value("id").toString(); }
    QJsonObject defaults() const { return model.value("defaults").toObject(); }

    // Only the active page owns input connections. Detach it before updating
    // controls so focus-out signals from an old scene cannot edit the new one.
    void rebuild(bool keepPosition=false) {
        int position=keepPosition ? scroll->verticalScrollBar()->value() : 0;
        QString focus;
        if (auto *old=scroll->takeWidget()) {
            if (keepPosition && old->focusWidget()) focus=old->focusWidget()->objectName();
            for (auto *child : old->findChildren<QWidget*>()) child->blockSignals(true);
            old->hide();
            old->deleteLater();
        }
        auto *page=new QWidget;
        body=new QVBoxLayout(page);
        body->setContentsMargins(0,0,0,0);
        body->setSpacing(13);
        if (tab=="Image") image();
        else if (tab=="Motion") motion();
        else if (tab=="Scene") sceneControls();
        else if (tab=="Framing") framing();
        else if (tab=="Seasons") seasons();
        else paletteList();
        body->addStretch();
        scroll->setWidget(page);
        scroll->verticalScrollBar()->setValue(position);
        if (!focus.isEmpty()) {
            if (auto *control=page->findChild<QWidget*>(focus)) control->setFocus();
        }
    }

    void edit(const QJsonObject &patch,bool redraw=false) {
        QJsonObject changes;
        for (auto it=patch.begin();it!=patch.end();++it) {
            if (scene.value(it.key())==it.value()) continue;
            scene.insert(it.key(),it.value());
            changes.insert(it.key(),it.value());
        }
        if (redraw) rebuild(true);
        else if (tab=="Image") {
            if (auto *reset=scroll->widget()->findChild<QPushButton*>("originalColors")) {
                if (id()=="image") reset->setChecked(originalPhotoColors());
                else reset->setVisible(colors(scene)!=colors(defaults()));
            }
        }
        if (!changes.isEmpty() && edited) edited(changes);
    }

    // Scrolling through a long panel should not accidentally change values.
    bool eventFilter(QObject *watched,QEvent *event) override {
        if (event->type()==QEvent::Wheel && !static_cast<QWidget*>(watched)->hasFocus()) {
            event->ignore();
            return true;
        }
        return QWidget::eventFilter(watched,event);
    }
    void wheelFocus(QWidget *control) {
        control->setFocusPolicy(Qt::StrongFocus);
        control->installEventFilter(this);
    }

    static QPushButton *button(const QString &label,const QString &key) {
        auto *b=new QPushButton(label);
        b->setObjectName(key);
        b->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        b->setMinimumWidth(1);
        b->setCursor(Qt::PointingHandCursor);
        return b;
    }
    QHBoxLayout *row(int spacing=9) {
        auto *layout=new QHBoxLayout;
        layout->setSpacing(spacing);
        body->addLayout(layout);
        return layout;
    }
    void note(const QString &text) {
        auto *label=new QLabel(text);
        label->setProperty("muted",true);
        label->setWordWrap(true);
        label->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        body->addWidget(label);
    }
    void divider() {
        auto *line=new QFrame;
        line->setFixedHeight(1);
        line->setProperty("separator",true);
        body->addWidget(line);
    }
    void toggle(const QString &text,const QString &key,bool redraw=false) {
        auto *box=new Switch(text);
        box->setObjectName(key);
        box->setChecked(scene.value(key).toBool());
        body->addWidget(box);
        connect(box,&QCheckBox::toggled,this,[this,key,redraw](bool checked) {
            edit({{key,checked}},redraw);
        });
    }
    void slider(const QString &label,const QString &key,int lo,int hi,bool percent=true) {
        auto *line=row();
        auto *caption=new QLabel(label);
        caption->setFixedWidth(88);
        caption->setWordWrap(true);
        auto *track=new QSlider(Qt::Horizontal);
        track->setAccessibleName(label);
        track->setMinimumHeight(36);
        track->setCursor(Qt::PointingHandCursor);
        track->setObjectName(key);
        track->setRange(lo,hi);
        track->setValue(scene.value(key).toInt());
        wheelFocus(track);
        QSpinBox *number=key=="timeOfDay" ? new SceneClock : new QSpinBox;
        number->setAccessibleName(label+" value");
        number->setObjectName(key+"Value");
        number->setButtonSymbols(QAbstractSpinBox::NoButtons);
        number->setLayoutDirection(Qt::LeftToRight);
        number->setAlignment(Qt::AlignCenter);
        number->setKeyboardTracking(false);
        number->setRange(lo,hi);
        if (percent) number->setSuffix("%");
        number->setValue(track->value());
        // Include the suffix and the platform's editor margins at the chosen font size.
        number->ensurePolished();
        number->setFixedWidth(qMax(62,number->sizeHint().width()));
        wheelFocus(number);
        line->addWidget(caption);
        line->addWidget(track,1);
        line->addWidget(number);
        connect(number,&QSpinBox::valueChanged,track,&QSlider::setValue);
        connect(track,&QSlider::valueChanged,number,&QSpinBox::setValue);
        connect(track,&QSlider::valueChanged,this,[this,key](int value) {
            if (key=="timeOfDay" && scene.value("dayCycle").toBool()) {
                auto *cycle=scroll->widget()->findChild<QCheckBox *>("dayCycle");
                QSignalBlocker block(cycle);
                cycle->setChecked(false);
                edit({{key,value},{"dayCycle",false}});
            } else edit({{key,value}});
        });
    }
    void parameter(const QJsonObject &spec) {
        const QString key=spec.value("key").toString();
        slider(spec.value("label").toString(),key,spec.value("min").toInt(),spec.value("max").toInt(),
               key!="birds" && key!="timeOfDay" && key!="planets" && key!="shoal" && key!="plankton" && key!="motes" && key!="fireflies");
    }

    void choices(const QString &label,const QString &key,const QStringList &items,int selected,
                 std::function<void(int)> activate) {
        note(label);
        auto *line=row(5);
        auto *group=new QButtonGroup(body->parentWidget());
        group->setObjectName(key);
        int i=0;
        for (const auto &name : items) {
            auto *b=button(name,key+QString::number(++i));
            b->setCheckable(true);
            b->setChecked(i==selected);
            group->addButton(b,i);
            line->addWidget(b,1);
        }
        connect(group,&QButtonGroup::idClicked,this,activate);
    }

    void color(const QString &label,const QString &key,QVBoxLayout *section=nullptr) {
        auto *line=new QHBoxLayout;
        line->setSpacing(10);
        (section ? section : body)->addLayout(line);
        auto *swatch=button("",key);
        swatch->setAccessibleName(label);
        swatch->setToolTip("Choose "+label.toLower());
        swatch->setFixedSize(22,22);
        auto *hex=new QLineEdit(scene.value(key).toString().toUpper());
        hex->setAccessibleName(label+" hex color");
        hex->setObjectName(key+"Hex");
        hex->setProperty("hex",true);
        hex->setAlignment(Qt::AlignRight);
        hex->setMaxLength(7);
        hex->setFixedWidth(80);
        auto *caption=button(label,key+"Label");
        caption->setStyleSheet("text-align: left; padding: 0;");
        caption->setProperty("large",true);
        auto *next=button("",key+"Picker");
        next->setIcon(glyph(Glyph::Next));
        next->setAccessibleName(swatch->toolTip());
        next->setFixedWidth(18);
        next->setStyleSheet("padding: 0;");
        for (auto *b : {caption,next}) {
            b->setFocusPolicy(Qt::NoFocus);
            connect(b,&QPushButton::clicked,swatch,&QPushButton::click);
        }
        line->addWidget(swatch);
        line->addWidget(caption,1);
        line->addWidget(hex);
        line->addWidget(next);
        swatch->setProperty("swatch",true);
        const auto paint=[swatch](const QString &value) {
            swatch->setStyleSheet("QPushButton[swatch=\"true\"] { background:"+QColor(value).name()+"; }");
        };
        paint(hex->text());
        const auto choose=[this,key,paint](const QString &value,bool source=false) {
            paint(value);
            QJsonObject patch{{key,value}};
            if (id()=="image" && (key=="ink" || key=="glow"))
                patch.insert("sourceColors",source);
            edit(patch);
        };
        connect(hex,&QLineEdit::textEdited,this,[choose](QString text) {
            if (!text.startsWith('#')) text.prepend('#');
            if (text.size()!=7 || !QColor(text).isValid()) return;
            choose(text.toUpper());
        });
        connect(hex,&QLineEdit::editingFinished,this,[this,key,hex] {
            hex->setText(scene.value(key).toString().toUpper());
        });
        connect(swatch,&QPushButton::clicked,this,[this,swatch,label,key,hex,choose] {
            const QString original=scene.value(key).toString();
            const bool source=scene.value("sourceColors").toBool();
            auto *picker=new QColorDialog(QColor(original),swatch);
            picker->setWindowTitle(label);
            picker->setAttribute(Qt::WA_DeleteOnClose);
            const auto preview=[hex,choose](const QColor &next) {
                hex->setText(next.name().toUpper());
                choose(hex->text());
            };
            connect(picker,&QColorDialog::currentColorChanged,this,preview);
            connect(picker,&QColorDialog::colorSelected,this,preview);
            connect(picker,&QDialog::rejected,this,[choose,original,source,hex] {
                hex->setText(original.toUpper());
                choose(original,source);
            });
            picker->open();
        });
    }

    static QJsonObject colors(const QJsonObject &source) {
        QJsonObject result;
        for (const auto &key : {"ink","glow","bg","accent","starColor","moonColor"})
            if (source.contains(key)) result.insert(key,source.value(key));
        return result;
    }
    bool originalPhotoColors() const {
        return scene.value("sourceColors").toBool() && !scene.value("invert").toBool() &&
               scene.value("bg")==defaults().value("bg");
    }
    void image() {
        const bool pet=category()=="Animals";
        auto *tones=new QVBoxLayout;
        tones->setSpacing(3);
        body->addLayout(tones);
        color(pet?"Markings":"Text","ink",tones);
        color(pet?"Fur":"Glow","glow",tones);
        color("Background","bg",tones);
        divider();
        slider("Glow level","glowLevel",0,200);
        slider("Scale","size",25,200);
        if (id()=="image") toggle("Invert image","invert");
        choices("Detail","detail",{"Coarse","Classic","Fine","Ultra"},scene.value("detail").toInt(),
                [this](int value) {edit({{"detail",value}});});
        if (id()=="image" && !rgb) {
            note("Choose the original image again to use its colors.");
            return;
        }
        auto *reset=button("Original colors","originalColors");
        body->addWidget(reset);
        if (id()=="image") {
            reset->setCheckable(true);
            reset->setChecked(originalPhotoColors());
            connect(reset,&QPushButton::clicked,this,[this] {
                edit({{"sourceColors",true},{"bg",defaults().value("bg")},{"invert",false}},true);
            });
        } else {
            reset->setVisible(colors(scene)!=colors(defaults()));
            connect(reset,&QPushButton::clicked,this,[this] {edit(colors(defaults()),true);});
        }
    }
    void motion() {
        const bool jupiter=id()=="jupiter";
        if (jupiter) {
            auto *line=row();
            auto *rates=new Selector;
            rates->setObjectName("orbitSpeed");
            rates->setAccessibleName("Orbit speed");
            for (const auto &rate : orbitSpeeds)
                rates->addItem(QString::number(rate.toInt())+"×",rate.toInt());
            rates->setCurrentIndex(rates->findData(scene.value("orbitSpeed").toInt()));
            wheelFocus(rates);
            line->addWidget(new QLabel("Orbit speed"),1);
            line->addWidget(rates);
            connect(rates,&QComboBox::currentIndexChanged,this,[this,rates] {
                edit({{"orbitSpeed",rates->currentData().toInt()}});
            });
            note("Choose 1× to follow the system clock.");
        } else if (id()!="image") {
            toggle(category()=="Animals" ? "Run" : category()=="Ocean" ? "Swim" : "Animate scene","motion");
            if (category()=="Space") parameter(model.value("controls").toArray().last().toObject());
        }
        toggle("Shimmer","shimmer");
        if (scene.value("stars").toBool()) {
            toggle("Star twinkle","starTwinkle");
            toggle("Star drift","starDrift");
        }
        slider(jupiter?"FX speed":"Speed","motionSpeed",1,200);
        divider();
        slider("FPS limit","fps",5,120,false);
        note("The FPS limit applies to the wallpaper.");
    }
    void pet() {
        QJsonArray options=coats;
        if (id()!="hamster") {
            auto original=defaults();
            original.insert("name","Original");
            options.replace(0,original);
        }
        QStringList names;
        int selected=0;
        for (const auto &item : options) {
            const auto option=item.toObject();
            names.append(option.value("name").toString());
            if (scene.value("ink")==option.value("ink") && scene.value("glow")==option.value("glow")
                && scene.value("accent")==option.value("accent")) selected=names.size();
        }
        choices("Coat","coat",names,selected,[this,options](int i) {
            const auto option=options.at(i-1).toObject();
            edit({{"ink",option.value("ink")},{"glow",option.value("glow")},{"accent",option.value("accent")}},true);
        });
        color(id()=="hamster"?"Paws and ears":"Accent","accent");
        divider();
        toggle("Paw prints","tracks");
        if (output=="macos" || output=="windows") {
            toggle("Mouse interaction","interact");
            note(output=="macos" ?
                "On the desktop, hold Option to lead your pet. Hold Shift and Option and stroke its back to pet it." :
                "On the desktop, hold Ctrl to lead your pet. Hold Shift and stroke its back to pet it.");
        } else if (output=="wayland") {
            toggle("Mouse interaction","interact");
            note("Hold the right mouse button on the desktop to lead your pet. Hold the left button and stroke its back to pet it.");
        } else note("Mouse interaction is available with direct Wayland output.");
    }
    void sceneControls() {
        if (category()=="Animals") return pet();
        const auto controls=model.value("controls").toArray();
        if (category()=="Architecture") {
            toggle("Day cycle","dayCycle");
            for (const auto &spec:controls) parameter(spec.toObject());
            color("Accent","accent");
            color("Lights","starColor");
            note("Move the clock to hold a time. A full cycle takes 90 seconds at normal speed.");
            return;
        }
        if (id()=="jupiter") {
            toggle("Moons and shadows","moons",true);
            if (scene.value("moons").toBool()) color("Moon color","moonColor");
        } else {
            for (int i=0;i<3;i++) parameter(controls.at(i).toObject());
            color("Accent","accent");
        }
        divider();
        if (category()=="Space") {
            toggle("Stars","stars",true);
            if (scene.value("stars").toBool()) {
                slider("Amount","starCount",1,600,false);
                color("Star color","starColor");
            }
        } else {
            for (int i=3;i<controls.size();i++) parameter(controls.at(i).toObject());
            if (category()=="Nature") {
                color("Firefly color","starColor");
                if (output=="wayland" || output=="macos" || output=="windows") {
                    toggle("Mouse interaction","interact");
                    note("Sweep sideways over the desktop to stir the wind.");
                } else note("Mouse interaction is available with direct Wayland output.");
            } else color(id()=="koi"?"Mote color":"Water life","starColor");
        }
    }
    void framing() {
        choices("Frame","framing",{"Fit","Crop","Stretch"},scene.value("framing").toInt(),
                [this](int i) {edit({{"framing",i},{"size",100}},true);});
        slider("Scale","size",25,200);
        divider();
        slider("Horizontal","alignX",0,100);
        slider("Vertical","alignY",0,100);
        auto *center=button("Center image","centerImage");
        body->addWidget(center);
        connect(center,&QPushButton::clicked,this,[this] {edit({{"alignX",50},{"alignY",50}},true);});
        note("An axis moves when the picture and screen sizes differ.");
    }
    void seasons() {
        const QStringList names={"Snow","Petals","Seeds","Leaves"};
        const QStringList keys={"snowColor","petalColor","seedColor","leafColor"};
        const int current=scene.value("season").toInt(1);
        choices("Particles","season",names,current,[this](int i) {
            const int amount=scene.value("snow").toInt();
            edit({{"season",i},{"snow",amount?amount:44}},true);
        });
        slider("Amount","snow",0,240,false);
        slider("Fall speed","speed",1,200);
        color(names.at(current-1)+" color",keys.at(current-1));
        note("Set the amount to zero to turn particles off.");
    }

    static QIcon swatches(const QJsonObject &palette) {
        QPixmap pixels(172,40);
        pixels.setDevicePixelRatio(2);
        pixels.fill(Qt::transparent);
        QPainter painter(&pixels);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QColor("#858585"));
        int x=1;
        for (const auto &key : {"ink","glow","bg","accent"}) {
            painter.setBrush(QColor(palette.value(key).toString()));
            painter.drawRoundedRect(x,1,18,18,3,3);
            x+=22;
        }
        painter.end();
        return QIcon(pixels);
    }

    bool confirm(const QString &question) {
        QMessageBox dialog(QMessageBox::Question,"Palettes",question,
                           QMessageBox::Yes|QMessageBox::Cancel,this);
        dialog.setTextFormat(Qt::PlainText);
        dialog.setDefaultButton(QMessageBox::Cancel);
        return dialog.exec()==QMessageBox::Yes;
    }
    void publishPalettes() {
        rebuild(true);
        if (palettesEdited) palettesEdited(custom);
    }
    void savePalette(const QString &name) {
        auto item=colors(scene);
        item.insert("name",name);
        for (int i=0;i<custom.size();i++) {
            if (custom.at(i).toObject().value("name").toString()!=name) continue;
            if (confirm("Replace palette “"+name+"”?")) {
                custom.replace(i,item);
                publishPalettes();
            }
            return;
        }
        if (custom.size()>=100) {
            QMessageBox::warning(this,"Palettes","Delete a palette before saving another. You can keep up to 100.");
            return;
        }
        custom.prepend(item);
        publishPalettes();
    }
    void paletteList() {
        auto *line=row();
        auto *field=new QLineEdit;
        field->setObjectName("paletteName");
        field->setPlaceholderText("Palette name");
        field->setMaxLength(40);
        auto *save=button("Save colors","savePalette");
        save->setProperty("primary",true);
        save->setMinimumWidth(118);
        save->setEnabled(false);
        line->addWidget(field,1);
        line->addWidget(save);
        connect(field,&QLineEdit::textChanged,save,[save](const QString &text) {
            save->setEnabled(!text.trimmed().isEmpty());
        });
        connect(field,&QLineEdit::returnPressed,save,&QPushButton::click);
        connect(save,&QPushButton::clicked,this,[this,field] {savePalette(field->text().trimmed());});

        for (int i=0;i<custom.size()+presets.size();i++) {
            const bool user=i<custom.size();
            const auto entry=(user?custom.at(i):presets.at(i-custom.size())).toObject();
            const QString name=entry.value("name").toString();
            auto *strip=row();
            auto *apply=button("","palette"+QString::number(i));
            apply->setText(apply->fontMetrics().elidedText(name,Qt::ElideRight,user?115:185).replace("&","&&"));
            apply->setToolTip(name.toHtmlEscaped());
            apply->setAccessibleName(name);
            apply->setIcon(swatches(entry));
            apply->setIconSize(QSize(86,20));
            apply->setCheckable(true);
            apply->setProperty("paletteRow",true);
            auto patch=colors(entry);
            if (id()=="image") patch.insert("sourceColors",false);
            if (!scene.contains("starColor")) patch.remove("starColor");
            else if (category()=="Space" && !patch.contains("starColor")) patch.insert("starColor",entry.value("ink"));
            if (!scene.contains("moonColor")) patch.remove("moonColor");
            else if (!patch.contains("moonColor")) patch.insert("moonColor",entry.value("ink"));
            bool active=true;
            for (auto it=patch.begin();it!=patch.end();++it)
                if (scene.value(it.key())!=it.value()) active=false;
            apply->setChecked(active);
            strip->addWidget(apply,1);
            connect(apply,&QPushButton::clicked,this,[this,patch] {edit(patch,true);});
            if (user) {
                auto *remove=button("Delete","deletePalette"+QString::number(i));
                remove->setFixedWidth(78);
                remove->setAccessibleName("Delete "+name);
                strip->addWidget(remove);
                connect(remove,&QPushButton::clicked,this,[this,name] {
                    if (!confirm("Delete palette “"+name+"”?")) return;
                    for (int j=0;j<custom.size();j++) {
                        if (custom.at(j).toObject().value("name").toString()==name) {
                            custom.removeAt(j);
                            publishPalettes();
                            return;
                        }
                    }
                });
            }
        }
    }
};
