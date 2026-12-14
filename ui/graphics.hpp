// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "mesh.hpp"
#include <memory>
namespace noire::view {
// Private to the editor module. No context or native window crosses the ABI.
class Graphics {
    struct Core;
    std::unique_ptr<Core> core;
public:
    Graphics();
    ~Graphics();
    Graphics(const Graphics&)=delete;
    void prepare(QSize resolution,const Orbit& view,const Instrument& model);
    QImage render(const Instrument& model);
    QString name()const;
};
}
