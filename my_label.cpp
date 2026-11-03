#include "my_label.h"

my_label::my_label(QWidget *parent) : QLabel(parent), x(0), y(0)
{
    setMouseTracking(true);
}

void my_label::mouseMoveEvent(QMouseEvent *ev)
{
    QPoint pos = ev->pos();
    if (pos.x() >= 0 && pos.y() >= 0 &&
        pos.x() < width() && pos.y() < height())
        emit sendMousePosition(pos);
}

void my_label::mousePressEvent(QMouseEvent *ev)
{
    if (ev->button() == Qt::LeftButton)
    {
        x = ev->position().toPoint().x();
        y = ev->position().toPoint().y();
        emit Mouse_Pos();
    }
}
