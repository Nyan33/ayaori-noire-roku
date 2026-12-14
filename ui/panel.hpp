// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "stage.hpp"
#include "controls.hpp"
#include <QScrollArea>
#include <QTimer>
namespace noire::view {
class Panel final:public QWidget{
    AyEditorHostV1 host;
    Stage stage;
    Values parameters=defaults();
    std::array<Knob*,Controls> knobs{};
    std::array<Button*,6> performance{};
    Button* full; Button* detail; Button* strings; Button* ampPage;
    Button* keys; Button* amplifier; Button* cabinet;
    Choice* direction;Choice* legato;
    QWidget* legend=nullptr;
    QTimer tick;
    bool showAmp=false;
    int header=56,deck=205,bar=63,edge=21,outputX=808;
    unsigned technique=0;
    void change(Control id,float value);
    void page(bool isAmp);
    void camera(bool isDetail);
    void observe();
    void position();
    void keyMap();
    void closeMap();
    void paintEvent(QPaintEvent*)override;
    void resizeEvent(QResizeEvent*)override;
    void keyPressEvent(QKeyEvent*)override;
    void showEvent(QShowEvent*)override;
    void hideEvent(QHideEvent*)override;
    bool eventFilter(QObject*,QEvent*)override;
public:
    explicit Panel(AyEditorHostV1 callbacks);
    void cancel();
};
class Editor final:public QScrollArea{
    ::noire::view::Panel* panel;
    bool event(QEvent*)override;
public:
    explicit Editor(AyEditorHostV1 callbacks);
};
}
