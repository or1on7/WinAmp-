#include "app/SeekSlider.hpp"

#include <QMouseEvent>
#include <QStyle>

SeekSlider::SeekSlider(Qt::Orientation orientation, QWidget *parent)
    : QSlider(orientation, parent)
{
}

int SeekSlider::valueFromPosition(qreal x) const
{
    return QStyle::sliderValueFromPosition(minimum(), maximum(), qRound(x), width(), false);
}

void SeekSlider::updateFromPosition(qreal x)
{
    const int value = valueFromPosition(x);
    setValue(value);
    emit sliderMoved(value);
}

void SeekSlider::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        setSliderDown(true);
        setFocus(Qt::MouseFocusReason);
        updateFromPosition(event->position().x());
        event->accept();
        return;
    }
    QSlider::mousePressEvent(event);
}

void SeekSlider::mouseMoveEvent(QMouseEvent *event)
{
    if (isSliderDown() && (event->buttons() & Qt::LeftButton)) {
        updateFromPosition(event->position().x());
        event->accept();
        return;
    }
    QSlider::mouseMoveEvent(event);
}

void SeekSlider::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && isSliderDown()) {
        setSliderDown(false);
        emit sliderReleased();
        event->accept();
        return;
    }
    QSlider::mouseReleaseEvent(event);
}
