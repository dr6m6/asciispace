#pragma once
#include <QtWidgets>

inline QString studioStyle(const QFont &font) {
    return QStringLiteral(R"(
    QWidget { font-family: "%1"; font-size: 12px; color: white; selection-background-color: white; selection-color: black; }
    QWidget#studio, QDialog, QMessageBox { background: black; }
    QLabel { background: transparent; }
    QLabel[muted="true"] { color: #c7c7c7; }
    QLabel#brand { font-size: 19px; font-weight: 700; }
    QLabel#subject { font-size: 14px; font-weight: 700; }
    QLabel#notice { background: #1b1c1c; border-radius: 5px; padding: 6px; }
    QFrame[separator="true"] { background: #242424; border: 0; }
    QScrollArea, QScrollArea > QWidget, QScrollArea > QWidget > QWidget { background: transparent; border: none; }
    QPushButton, QToolButton, QComboBox, QLineEdit, QAbstractSpinBox {
        background: transparent; border: 1px solid transparent; border-radius: 5px;
        min-height: 27px; padding: 0 9px;
    }
    QPushButton[large="true"] { min-height: 34px; }
    QPushButton[tab="true"], QPushButton[scene="true"] { padding: 0 2px; }
    QLineEdit, QPushButton[secondary="true"] { background: #1b1c1c; }
    QLineEdit[hex="true"] { background: transparent; padding: 0; }
    QSpinBox { background: #1b1c1c; color: white; border: 1px solid #393939; padding: 0 4px; }
    /* Qt 6.11 clips the editor at the x coordinate of the right button
       even with NoButtons. Anchor both empty button rects on the left. */
    QSpinBox::up-button, QSpinBox::down-button { subcontrol-position: left center; }
    QSpinBox QLineEdit {
        background: #1b1c1c; color: white; selection-color: black; selection-background-color: white;
        border: 0; min-height: 0; padding: 0;
    }
    QPushButton:hover, QToolButton:hover, QComboBox:hover, QLineEdit[hex="true"]:hover { background: #303030; }
    QSpinBox:hover { border-color: #666; }
    QPushButton:checked, QToolButton:checked, QPushButton[primary="true"] {
        background: white; color: black;
    }
    QPushButton:checked:hover, QPushButton[primary="true"]:hover, QPushButton:pressed,
    QToolButton:pressed { background: #c7c7c7; color: black; }
    QPushButton:disabled, QToolButton:disabled, QComboBox:disabled, QLineEdit:disabled {
        background: #101010; color: #858585;
    }
    QPushButton:focus, QToolButton:focus, QComboBox:focus, QLineEdit:focus, QAbstractSpinBox:focus {
        border-color: #888;
    }
    QComboBox { padding: 0 2px 0 6px; }
    QComboBox[selector="true"]::drop-down { border: 0; width: 18px; }
    QComboBox[selector="true"]::down-arrow { image: none; }
    QComboBox QAbstractItemView, QListWidget { background: black; border: 1px solid #303030; outline: 0; }
    QListWidget::item { padding: 8px; }
    QPushButton[swatch="true"] { border-color: #666; padding: 0; min-height: 0; }
    QPushButton[swatch="true"]:hover, QPushButton[swatch="true"]:focus { border-color: white; }
    QPushButton[paletteRow="true"] { text-align: left; padding-left: 5px; }
    QPushButton[paletteRow="true"]:checked { background: #1b1c1c; color: white; }
    QPushButton[paletteRow="true"]:hover { background: #303030; color: white; }
    QSlider::groove:horizontal { height: 8px; background: #c7c6c6; border-radius: 4px; }
    QSlider::sub-page:horizontal { background: white; border-radius: 4px; }
    QSlider::handle:horizontal {
        width: 16px; margin: -5px 0; background: black; border: 1px solid #c7c6c6; border-radius: 9px;
    }
    QSlider::handle:horizontal:hover, QSlider::handle:horizontal:focus { background: #404040; border-color: white; }
    QScrollBar:vertical { background: transparent; width: 6px; margin: 0; }
    QScrollBar::handle:vertical { background: #606060; border-radius: 3px; min-height: 24px; }
    QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
    QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
    QToolTip { color: white; background: #1b1c1c; border: 1px solid #555; padding: 4px; }
    )").arg(QFontInfo(font).family());
}

// Small line icons stay legible even on systems without a symbolic icon theme.
enum class Glyph { Folder, Templates, Save, Play, Pause, Expand, Next };

inline QIcon glyph(Glyph shape) {
    QPixmap pix(32,32);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(2,2);
    p.setPen(QPen(Qt::white,1.3,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    switch (shape) {
    case Glyph::Folder:
    case Glyph::Templates:
        if (shape==Glyph::Templates) {
            p.drawPolyline(QPolygonF{{1,6},{1,15},{10,15}});
            p.translate(2,-1);
            p.scale(.88,.9);
        }
        p.drawPolygon(QPolygonF{{2,3},{6,3},{8,5},{14,5},{14,13},{2,13}});
        break;
    case Glyph::Save:
        p.drawLine(8,2,8,10);
        p.drawPolyline(QPolygonF{{5,7},{8,10},{11,7}});
        p.drawPolyline(QPolygonF{{2,10},{2,14},{14,14},{14,10}});
        break;
    case Glyph::Play:
        p.drawPolygon(QPolygonF{{5,3},{13,8},{5,13}});
        break;
    case Glyph::Pause:
        p.drawLine(5,3,5,13);
        p.drawLine(11,3,11,13);
        break;
    case Glyph::Expand:
        p.translate(8,8);
        for (int i=0;i<4;i++) {
            p.drawPolyline(QPolygonF{{-6,-2},{-6,-6},{-2,-6}});
            p.rotate(90);
        }
        break;
    case Glyph::Next:
        p.drawPolyline(QPolygonF{{6,4},{10,8},{6,12}});
        break;
    }
    p.end();
    return QIcon(pix);
}

inline QIcon pixelIcon() {
    QPixmap pix(64,64);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#000000"));
    p.drawRoundedRect(pix.rect(), 13, 13);
    p.setBrush(QColor("#ffffff"));
    auto star = [&](int x, int y, int s) {
        for (int i = -3; i <= 3; ++i) {
            const int r = i == 0 ? 3 : (qAbs(i) == 1 ? 1 : 0);
            p.drawRect(x - r*s - s/2, y + i*s - s/2, (2*r+1)*s, s);
        }
    };
    star(24,34,6);
    star(48,14,3);
    star(49,48,2);
    return QIcon(pix);
}

class Selector final : public QComboBox {
public:
    Selector() { setProperty("selector",true); }

protected:
    void paintEvent(QPaintEvent *event) override {
        QComboBox::paintEvent(event);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(Qt::white,1.3,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.translate(width()-12,height()/2);
        p.drawPolyline(QPolygonF{{-3,-1},{0,2},{3,-1}});
    }
};

class Switch final : public QCheckBox {
public:
    explicit Switch(const QString &label) : QCheckBox(label) {
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }
    QSize sizeHint() const override {
        return {fontMetrics().horizontalAdvance(text()) + 52, qMax(29,fontMetrics().height() + 6)};
    }
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    bool hitButton(const QPoint &p) const override { return rect().contains(p); }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (!isEnabled()) p.setOpacity(.6);
        p.setPen(Qt::white);
        p.drawText(rect().adjusted(0,0,-50,0),Qt::AlignVCenter|Qt::AlignLeft,text());
        const QRectF track(width()-40, (height()-24)/2., 40,24);
        p.setPen(Qt::NoPen);
        p.setBrush(isChecked() ? QColor(Qt::white) : QColor("#c7c6c6"));
        p.drawRoundedRect(track,12,12);
        p.setBrush((underMouse() || hasFocus()) ? QColor("#414141") : QColor(Qt::black));
        p.drawEllipse(track.topLeft()+QPointF(isChecked()?28:12,12),9,9);
    }
};

class Preview final : public QWidget {
public:
    QImage frame;
    bool oneToOne = false;
    std::function<void()> expand;
    Preview() {
        setObjectName("preview");
        setMinimumSize(300,144);
        QSizePolicy sizing(QSizePolicy::Expanding,QSizePolicy::Preferred);
        sizing.setHeightForWidth(true);
        setSizePolicy(sizing);
        setToolTip("Double-click for full screen");
    }
    QSize sizeHint() const override { return {360,203}; }
    int heightForWidth(int w) const override { return qRound(w*9./16); }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(),Qt::black);
        if (frame.isNull()) {
            p.setPen(QColor("#c7c7c7"));
            p.drawText(rect(),Qt::AlignCenter, "Loading preview…");
            return;
        }
        if (oneToOne) {
            const auto scale=devicePixelRatioF();
            frame.setDevicePixelRatio(scale);
            p.drawImage(QPointF(qRound((width()*scale-frame.width())/2)/scale,
                                qRound((height()*scale-frame.height())/2)/scale),frame);
        } else {
            const auto size = frame.size().scaled(this->size(),Qt::KeepAspectRatio);
            const QRect target(QPoint((width()-size.width())/2, (height()-size.height())/2),size);
            if (!window()->isFullScreen()) {
                QPainterPath clip;
                clip.addRoundedRect(target,5,5);
                p.setRenderHint(QPainter::Antialiasing);
                p.setClipPath(clip);
            }
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(target,frame);
        }
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton) expand();
    }
};
