#pragma once

#include <QKeyEvent>
#include <QtMath>
#include <QPainter>
#include <QWidget>
#include <Window.h>
#include <memory>

// Qt supplies the event loop and image storage. PipeView owns layout,
// hit testing, keyboard navigation, state changes and all rendered pixels.
class PipeViewSurface : public QWidget {
public:
    explicit PipeViewSurface(PipeViewForm &model, QWidget *parent)
        : QWidget(parent), form(model)
    {
        setFocusPolicy(Qt::StrongFocus);
        setMinimumWidth(320);
        setMinimumHeight(rowHeight);
        FormSetDark(&form, 1);
    }

    QSize sizeHint() const override { return {720, rowHeight * FormLines(720)}; }

protected:
    virtual void modelChanged() = 0;

    // A toolbar can expose a prefix of whole form rows. Keep the input
    // viewport and focus order identical to what is painted.
    void setToolbarRows(int rows, qreal scale)
    {
        density = scale;
        visibleRows = rows;
        state.focus = -1;
        state.pressed = -1;
        state.scroll = 0;
        setFixedHeight(qRound(rows * rowHeight * density));
        update();
    }

    void paintEvent(QPaintEvent *) override
    {
        const auto scale = devicePixelRatioF();
        QImage frame(size() * scale, QImage::Format_RGB32);
        if (frame.isNull())
            return;
        frame.setDevicePixelRatio(scale);
        using Surface = std::unique_ptr<cairo_surface_t, decltype(&cairo_surface_destroy)>;
        Surface target(cairo_image_surface_create_for_data(frame.bits(), CAIRO_FORMAT_RGB24,
            frame.width(), frame.height(), int(frame.bytesPerLine())), cairo_surface_destroy);
        cairo_surface_set_device_scale(target.get(), scale * density, scale * density);
        if (paint_form(FormOwner(), target.get(), &form, logicalWidth(), state.focus, rowHeight,
                       state.scroll, visibleRows ? FormLines(logicalWidth()) * rowHeight : logicalHeight()) != 0) {
            setEnabled(false);
            return;
        }
        cairo_surface_flush(target.get());
        QPainter painter(this);
        if (!isEnabled())
            painter.setOpacity(0.55);
        painter.drawImage(0, 0, frame);
    }

    void resizeEvent(QResizeEvent *) override
    {
        state.height = logicalHeight();
        apply(FormResize);
    }

    void focusOutEvent(QFocusEvent *) override { apply(FormBlur); }

    void focusInEvent(QFocusEvent *event) override
    {
        if (event->reason() == Qt::TabFocusReason)
            apply(FormTab);
        if (event->reason() == Qt::BacktabFocusReason) {
            state.focus = visibleCount();
            apply(FormTab, 0, true);
        }
    }

    bool focusNextPrevChild(bool next) override
    {
        int index = state.focus + (next ? 1 : -1);
        while (index >= 0 && index < visibleCount()) {
            if (FormKind(index) != 0) {
                apply(FormTab, 0, !next);
                return true;
            }
            index += next ? 1 : -1;
        }
        return QWidget::focusNextPrevChild(next);
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->isAutoRepeat())
            return;
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
            apply(FormEnter);
        else if (event->key() == Qt::Key_Space)
            apply(FormSpace);
        else if (event->key() == Qt::Key_Backspace)
            apply(FormEdit, 0xff08);
        else if (event->text().size() == 1 && event->text().front().unicode() >= 33 &&
                 event->text().front().unicode() <= 126)
            apply(FormEdit, event->text().front().unicode());
        else
            QWidget::keyPressEvent(event);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (!rect().contains(event->position().toPoint()))
            return;
        if (event->button() == Qt::LeftButton)
            apply(FormDown, 0, false, event->position().toPoint());
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton)
            apply(FormUp, 0, false, event->position().toPoint());
    }

    void wheelEvent(QWheelEvent *event) override
    {
        if (visibleRows == 0)
            apply(FormWheel, 0, false, event->angleDelta());
        else
            event->ignore();
    }

private:
    static constexpr int rowHeight = 72;
    int visibleRows = 0;
    qreal density = 1.0;

    int logicalWidth() const { return qRound(width() / density); }
    int logicalHeight() const { return qRound(height() / density); }

    int visibleCount() const
    {
        if (!visibleRows)
            return FormCount();
        int index = 0;
        while (index < FormCount() && FormLine(index, logicalWidth()) < visibleRows)
            ++index;
        return index;
    }
    PipeViewForm &form;
    FormState state{-1, -1, 1, 0, 0};

    void apply(int action, unsigned long symbol = 0, bool shift = false, QPoint point = {})
    {
        int result = form_input(FormOwner(), &form, &state, action, symbol, shift,
                                qFloor(point.x() / density), qFloor(point.y() / density),
                                logicalWidth(), rowHeight);
        if (result < 0) {
            setEnabled(false);
            return;
        }
        if (result > 0) {
            update();
            modelChanged();
        }
    }
};
