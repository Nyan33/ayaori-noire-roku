// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "sdk/ayeditor.h"
#include "mesh.hpp"
#include <QWidget>
#include <QElapsedTimer>
#include <functional>
namespace noire::view {
class Stage final:public QWidget{
    AyEditorHostV1& host;
    Surface model;
    Camera guitar{},cache{};
    bool zoomed=false,rotating=false;
    Meters meters{};
    QSize raster;
    QImage display;
    QElapsedTimer time;
    QPoint origin;
    Camera saved{};
    int held=-1;
    uint32_t press=0;
    void play(int note);
    void release();
    void force();
    void overlay(QPainter& painter);
    void project();
    int findNote(QPointF point)const;
    void paintEvent(QPaintEvent*)override;
    void mousePressEvent(QMouseEvent*)override;
    void mouseReleaseEvent(QMouseEvent*)override;
    void mouseMoveEvent(QMouseEvent*)override;
    void mouseDoubleClickEvent(QMouseEvent*)override;
    void wheelEvent(QWheelEvent*)override;
    void keyPressEvent(QKeyEvent*)override;
    void keyReleaseEvent(QKeyEvent*)override;
    void focusOutEvent(QFocusEvent*)override;
    void hideEvent(QHideEvent*)override;
public:
    explicit Stage(AyEditorHostV1& host,QWidget* parent);
    void closeUp(bool frets);
    void sync(const Meters& snapshot);
    void stop();
};
}
