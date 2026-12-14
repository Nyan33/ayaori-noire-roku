// SPDX-License-Identifier: AGPL-3.0-only
#include "ui/panel.hpp"
#include <QApplication>
#include <QThread>

namespace {
using noire::view::Editor;
bool uiThread() noexcept{
    return qobject_cast<QApplication*>(QCoreApplication::instance())&&
        QThread::currentThread()==QCoreApplication::instance()->thread();
}
void* create(const AyEditorHostV1* host) noexcept{
    if(!uiThread()||!host||host->abi!=AY_EDITOR_ABI_V1||host->size<sizeof(*host)||host->reserved||
        !host->edit||!host->preview||!host->meters||!host->read||!host->asset||!host->assetBytes)return nullptr;
    try{return new Editor(*host);}catch(...){return nullptr;}
}
int32_t show(void* handle) noexcept{
    if(!uiThread()||!handle)return 0;
    try{
        auto* editor=static_cast<Editor*>(handle);
        if(editor->isMinimized())editor->showNormal();else editor->show();
        if(QApplication::platformName()!="offscreen"){
            editor->raise();editor->activateWindow();
        }
        return editor->isVisible()?1:0;
    }catch(...){return 0;}
}
int32_t visible(const void* handle) noexcept{
    return handle&&uiThread()&&static_cast<const Editor*>(handle)->isVisible()?1:0;
}
void closeEditor(void* handle) noexcept{
    if(handle&&uiThread())static_cast<Editor*>(handle)->close();
}
void destroy(void* handle) noexcept{
    if(handle&&uiThread()){
        auto* editor=static_cast<Editor*>(handle);
        editor->close();delete editor;
    }
}
constexpr AyEditorV1 api{AY_EDITOR_ABI_V1,sizeof(AyEditorV1),sizeof(noire::Meters),0,
    "org.ayaori.noire-six",create,show,visible,closeEditor,destroy};
}
extern "C" Q_DECL_EXPORT const AyEditorV1* ayaori_editor_v1(uint32_t requested){
    return requested==AY_EDITOR_ABI_V1?&api:nullptr;
}
