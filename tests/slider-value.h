#pragma once
// Exercise the painted editor as well as the value. A correct number in the
// model can still be clipped or invisible with a different system theme.
static bool readableSliderValue(QWidget &ui) {
    auto *box=ui.findChild<QSpinBox *>("sizeValue");
    auto *field=box ? box->findChild<QLineEdit *>() : nullptr;
    if (!field) {
        fprintf(stderr,"Missing scale editor.\n");
        return false;
    }
    const int width=field->contentsRect().width();
    const int needed=field->fontMetrics().horizontalAdvance(field->text())+4;
    const auto pixels=field->grab().toImage();
    int bright=0,dark=0;
    for (int y=0;y<pixels.height();++y)
        for (int x=0;x<pixels.width();++x) {
            const int v=qGray(pixels.pixel(x,y));
            bright+=v>155;
            dark+=v<65;
        }
    const bool ok=field->isVisible() && field->text()=="200%" && width>=needed && bright>20 && dark>bright;
    if (!ok) {
        fprintf(stderr,"Scale editor '%s' visible=%d width=%d needed=%d pixels=%dx%d bright=%d dark=%d\n",
            qPrintable(field->text()),int(field->isVisible()),width,needed,pixels.width(),pixels.height(),bright,dark);
    }
    return ok;
}
