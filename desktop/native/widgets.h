#pragma once
#include <QtWidgets>

inline QString studioStyle() {
    return R"(
    QWidget { color: #ecebef; }
    QWidget#studio, QDialog, QMessageBox { background: #101013; }
    QLabel { background: transparent; }
    QLabel[muted="true"] { color: #aaa9b4; font-size: 12px; }
    QLabel#brand { font-size: 20px; font-weight: 700; }
    QLabel#subject { font-size: 16px; font-weight: 600; }
    QLabel#notice { color: #ede3ff; background: #2a2435; border-radius: 6px; padding: 6px; }
    QFrame[separator="true"] { background: #2a2a31; border: 0; }
    QScrollArea, QScrollArea > QWidget, QScrollArea > QWidget > QWidget { background: transparent; border: none; }
    QPushButton, QToolButton, QComboBox, QLineEdit, QAbstractSpinBox {
        background: #1c1c21; border: 1px solid #33333b; border-radius: 6px; padding: 6px 9px;
        min-height: 17px;
    }
    QPushButton:hover, QToolButton:hover, QComboBox:hover { background: #29292f; border-color: #494852; }
    QPushButton:pressed, QToolButton:pressed { background: #3a3743; }
    QPushButton:checked, QToolButton:checked { background: #382d48; border-color: #9474bb; color: #f0deff; }
    QPushButton[tab="true"] { font-size: 12px; padding: 6px 2px; background: transparent;
        border: 0; border-radius: 0; border-bottom: 2px solid #303036; color: #acabb5; }
    QPushButton[tab="true"]:hover { color: white; background: #1a1a1f; }
    QPushButton[tab="true"]:checked { border-bottom-color: #d3a8ff; color: #efdfff; }
    QPushButton[scene="true"] { padding: 5px 3px; }
    QPushButton[tool="true"] { padding: 3px 7px; min-height: 20px; }
    QPushButton[primary="true"] { background: #e6d3ff; color: #211830; border-color: #e6d3ff; font-weight: 600; }
    QPushButton[primary="true"]:hover { background: #f1e7ff; }
    QPushButton:disabled, QCheckBox:disabled, QComboBox:disabled, QLineEdit:disabled { color: #706f7c; }
    QLineEdit, QAbstractSpinBox { background: #141417; padding: 5px 6px; selection-background-color: #68479a; }
    QPushButton:focus, QComboBox:focus, QLineEdit:focus, QAbstractSpinBox:focus { border-color: #b38de1; }
    QComboBox { padding-right: 19px; }
    QComboBox QAbstractItemView, QListWidget { background: #1c1c21; border: 1px solid #3c3b43;
        selection-background-color: #48385f; selection-color: white; outline: 0; }
    QListWidget::item { padding: 8px; }
    QCheckBox { spacing: 8px; }
    QCheckBox::indicator { width: 15px; height: 15px; border: 1px solid #55545f; border-radius: 5px; background: #1b1b20; }
    QCheckBox::indicator:checked { background: #d5b6fb; border-color: #d5b6fb; }
    QCheckBox::indicator:hover { border-color: #f3edff; }
    QSlider::groove:horizontal { height: 4px; background: #3d3c45; border-radius: 2px; }
    QSlider::sub-page:horizontal { background: #c3a0eb; border-radius: 2px; }
    QSlider::handle:horizontal { width: 14px; margin: -5px 0; background: #f2e7ff; border-radius: 7px; }
    QSlider::handle:horizontal:focus { background: #d5a5ff; }
    QScrollBar:vertical { background: transparent; width: 7px; margin: 0; }
    QScrollBar::handle:vertical { background: #46454e; border-radius: 3px; min-height: 24px; }
    QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
    QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
    QToolTip { color: #efebf5; background: #242328; border: 1px solid #494851; padding: 4px; }
    )";
}

inline QIcon pixelIcon() {
    QPixmap pix(64,64);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#19161e"));
    p.drawRoundedRect(pix.rect(), 13, 13);
    p.setBrush(QColor("#e3c9ff"));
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

class Switch final : public QCheckBox {
public:
    explicit Switch(QString label) : QCheckBox(label) {
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    }
    QSize sizeHint() const override {
        return {fontMetrics().horizontalAdvance(text()) + 54, qMax(32,fontMetrics().height() + 6)};
    }
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    bool hitButton(const QPoint &p) const override { return rect().contains(p); }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (!isEnabled()) p.setOpacity(.6);
        p.setPen(QColor("#e6e5ec"));
        p.drawText(rect().adjusted(1,0,-46,0),Qt::AlignVCenter|Qt::AlignLeft,text());
        const QRectF track(width()-39, (height()-21)/2., 38,21);
        p.setPen(hasFocus() ? QPen(QColor("#f2e1ff"),1.5) : QPen(Qt::NoPen));
        p.setBrush(QColor(isChecked() ? "#d4afff" : underMouse() ? "#565660" : "#404048"));
        p.drawRoundedRect(track,10.5,10.5);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(isChecked() ? "#2a1c3e" : "#ededf4"));
        p.drawEllipse(track.topLeft()+QPointF(isChecked()?27.5:10.5,10.5),7.5,7.5);
    }
};

class Preview final : public QWidget {
public:
    QImage frame;
    bool oneToOne = false;
    std::function<void()> expand;
    Preview() {
        setObjectName("preview");
        setMinimumSize(320,180);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setToolTip("Double-click for full screen");
    }
    QSize sizeHint() const override { return {640,360}; }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(),Qt::black);
        if (frame.isNull()) {
            p.setPen(QColor("#aaa9b4"));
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
            p.setRenderHint(QPainter::SmoothPixmapTransform, true);
            p.drawImage(QRect(QPoint((width()-size.width())/2, (height()-size.height())/2), size),frame);
        }
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton) expand();
    }
};
