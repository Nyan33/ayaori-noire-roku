// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "sdk/ayeditor.h"
#include "dsp/controls.hpp"
#include <QComboBox>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <functional>

namespace noire::view {
QFont label(int px,int weight=550);
QFont numberFont(int px);
void gradient(QPainter& p,QRectF rect,QColor top,QColor bottom);
void ring(QPainter& p,QRectF r);
void horizontal(QPainter& p,int x,int y,int w);
enum class Style{Text,KeyMap,Switch,Technique};
class Button final:public QPushButton {
public:
    Style facet;
    QString prefix;
    Button(QString title,QString name,QWidget* parent,Style facet=Style::Text,QString prefix={});
    void select(bool state);
private:
    void paintEvent(QPaintEvent*)override;
    void keyPressEvent(QKeyEvent*)override;
};
class Choice final:public QComboBox {
public:
    explicit Choice(Control parameter,QWidget* parent);
private:
    void paintEvent(QPaintEvent*)override;
    void wheelEvent(QWheelEvent*)override;
};
class Knob final:public QSlider {
    Control parameter;
    QString title;
    float current=0,previous=0;
    QPoint start;
    bool active=false,hot=false;
    QLineEdit* field=nullptr;
    AyEditorHostV1& host;
    float low()const{return specs[parameter].minimum;}
    float high()const{return specs[parameter].maximum;}
    float step(bool fine=false)const;
    int decimals()const;
    bool emitChange(uint32_t gesture,float v);
    void moveTo(float v);
    void oneEdit(float v);
    void end(bool cancel);
    void enterNumber();
    void leaveNumber(bool apply);
    void paintEvent(QPaintEvent*)override;
    void mousePressEvent(QMouseEvent*)override;
    void mouseMoveEvent(QMouseEvent*)override;
    void mouseReleaseEvent(QMouseEvent*)override;
    void mouseDoubleClickEvent(QMouseEvent*)override;
    void keyPressEvent(QKeyEvent*)override;
    void wheelEvent(QWheelEvent*)override;
    void focusOutEvent(QFocusEvent*)override;
    void hideEvent(QHideEvent*)override;
    bool eventFilter(QObject*,QEvent*)override;
public:
    Knob(Control index,QString title,QString help,AyEditorHostV1& host,QWidget* parent);
    QString display()const;
    void sync(float value);
    void highlight(bool on);
    void cancel();
};
}
