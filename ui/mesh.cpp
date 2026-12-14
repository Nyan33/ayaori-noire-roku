// SPDX-License-Identifier: AGPL-3.0-only
#include "mesh.hpp"
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QtEndian>
#include <bit>
#include <stdexcept>
namespace noire::view {
namespace {
void require(bool ok){if(!ok)throw std::invalid_argument("Noire Six: unsupported or damaged 3D resource");}
uint32_t word(const uint8_t* p){return qFromLittleEndian<uint32_t>(p);}
float number(const uint8_t* p){
    const auto f=std::bit_cast<float>(word(p));require(std::isfinite(f)&&std::abs(f)<=2);return f;
}
P3 vector(const QJsonValue& source){
    auto a=source.toArray();require(a.size()>=3);
    return {float(a[0].toDouble()),float(a[1].toDouble()),float(a[2].toDouble())};
}
}
Instrument Instrument::decode(const uint8_t* src,uint32_t size) {
    // Bind this editor revision to its authored geometry. The host checks a
    // separate fingerprint before loading; neither check establishes trust.
    require(src&&size==1882056&&word(src)==0x46546c67u&&word(src+4)==2&&word(src+8)==size);
    require(QCryptographicHash::hash(QByteArrayView(reinterpret_cast<const char*>(src),
        size),QCryptographicHash::Sha256).toHex()=="f6ed793a95571ff1dd71433c756fb2e054a0e13878d370fb832724662672cffe");
    const auto jsonSize=word(src+12);
    require(jsonSize<size-28&&word(src+16)==0x4e4f534au);
    const auto root=QJsonDocument::fromJson(QByteArray::fromRawData(
        reinterpret_cast<const char*>(src+20),int(jsonSize))).object();
    const auto* data=src+28+jsonSize;
    const auto bytes=word(data-8);
    require(bytes==size-28-jsonSize&&word(data-4)==0x004e4942u);
    auto nodes=root["nodes"].toArray(),meshes=root["meshes"].toArray();
    auto materials=root["materials"].toArray(),buffers=root["buffers"].toArray();
    auto accessors=root["accessors"].toArray(),views=root["bufferViews"].toArray();
    require(buffers.size()==1&&!buffers.at(0).toObject().contains("uri")&&nodes.size()==7&&meshes.size()==7);
    auto payload=[&](int a,bool triangle){
        require(a>=0&&a<accessors.size());
        auto m=accessors.at(a).toObject();
        require(!m.contains("sparse")&&m["byteOffset"].toInt()==0&&
                m["componentType"].toInt()==(triangle?5123:5126)&&
                m["type"].toString()==(triangle?"SCALAR":"VEC3"));
        int i=m["bufferView"].toInt(-1),n=m["count"].toInt(-1);
        require(i>=0&&i<views.size()&&n>0&&n<=130000);
        auto v=views.at(i).toObject();
        int offset=v["byteOffset"].toInt(-1),len=v["byteLength"].toInt(-1);
        require(v["buffer"].toInt(-1)==0&&!v.contains("byteStride")&&offset>=0&&
                len==(triangle?2:12)*n&&unsigned(offset)<=bytes&&unsigned(len)<=bytes-unsigned(offset));
        return std::pair{data+offset,n};
    };
    Instrument result;
    for(int node=0;node<7;++node){
        auto item=nodes.at(node).toObject();
        require(item["mesh"].toInt(-1)==node&&item["name"].toString()==
                (node?QString("S%1").arg(7-node):QString("Body"))&&item.size()==2);
        auto groups=meshes.at(node).toObject()["primitives"].toArray();
        require(groups.size()==(node?1:12));
        for(auto g:groups){
            auto primitive=g.toObject();
            auto attr=primitive["attributes"].toObject();
            auto [p,n]=payload(attr["POSITION"].toInt(-1),false);
            auto [q,m]=payload(attr["NORMAL"].toInt(-1),false);
            auto [t,indices]=payload(primitive["indices"].toInt(-1),true);
            require(primitive["mode"].toInt(-1)==4&&n==m&&indices%3==0&&(!node||n==121*8));
            auto material=materials.at(primitive["material"].toInt(-1)).toObject();
            auto finish=material["pbrMetallicRoughness"].toObject();
            Part& part=node?result.strings[node-1]:result.body.emplace_back();
            part.finish={vector(finish["baseColorFactor"]),vector(material["emissiveFactor"]),
                         float(finish["metallicFactor"].toDouble()),float(finish["roughnessFactor"].toDouble()),
                         primitive["material"].toInt(-1)};
            part.positions.reserve(n);part.normals.reserve(n);part.indices.reserve(indices);
            for(int j=0;j<n;++j,p+=12,q+=12){
                part.positions.push_back(P3{number(p),number(p+4),number(p+8)}*1000.f);
                part.normals.push_back({number(q),number(q+4),number(q+8)});
            }
            for(int j=0;j<indices;++j,t+=2){
                auto index=qFromLittleEndian<uint16_t>(t);
                require(index<n);part.indices.push_back(index);
            }
        }
    }
    return result;
}
size_t Instrument::triangles() const{
    size_t count=0;
    for(const auto& part:body)count+=part.indices.size();
    for(const auto& part:strings)count+=part.indices.size();
    return count/3;
}
}
