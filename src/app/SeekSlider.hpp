#pragma once

#include <QSlider>

class QMouseEvent;

class SeekSlider final : public QSlider
{
public:
    explicit SeekSlider(Qt::Orientation orientation, QWidget *parent = nullptr);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    int valueFromPosition(qreal x) const;
    void updateFromPosition(qreal x);
};
