#pragma once

#include <QGraphicsView>
#include <QVector>

class QGraphicsPathItem;
class QGraphicsPolygonItem;

class FlightMap final : public QGraphicsView {
public:
    explicit FlightMap(QWidget *parent = nullptr);
    void updatePosition(double latitude, double longitude);
    void resetTrack();

protected:
    void resizeEvent(QResizeEvent *event) override;
    void drawBackground(QPainter *painter, const QRectF &rect) override;

private:
    QPointF origin_;
    QVector<QPointF> points_;
    QGraphicsPathItem *path_ = nullptr;
    QGraphicsPolygonItem *marker_ = nullptr;
    bool hasOrigin_ = false;
};
