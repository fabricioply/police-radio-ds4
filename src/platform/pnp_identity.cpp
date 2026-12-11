#include "platform/pnp_identity.hpp"
#include <windows.h>
#include <cfgmgr32.h>
#include <initguid.h>
#include <devpkey.h>
#include <algorithm>
#include <cwctype>
#include <optional>
#include <vector>
namespace ds4::discovery {
namespace {
std::wstring upper(std::wstring value) {
    std::transform(value.begin(),value.end(),value.begin(),[](wchar_t ch){return static_cast<wchar_t>(std::towupper(ch));});return value;
}
std::optional<std::vector<wchar_t>> node_text(DEVINST node,const DEVPROPKEY& key,DEVPROPTYPE expected) {
    DEVPROPTYPE type=0;ULONG bytes=0;
    if(CM_Get_DevNode_PropertyW(node,&key,&type,nullptr,&bytes,0)!=CR_BUFFER_SMALL||bytes==0||bytes>65536||bytes%sizeof(wchar_t))return {};
    std::vector<wchar_t> value(bytes/sizeof(wchar_t)+2,L'\0');
    if(CM_Get_DevNode_PropertyW(node,&key,&type,reinterpret_cast<PBYTE>(value.data()),&bytes,0)!=CR_SUCCESS||type!=expected)return {};
    return value;
}
std::optional<std::wstring> node_id(DEVINST node) {
    ULONG size=0;if(CM_Get_Device_ID_Size(&size,node,0)!=CR_SUCCESS||size==0||size>4096)return {};
    std::wstring value(size+1,L'\0');
    if(CM_Get_Device_IDW(node,value.data(),size+1,0)!=CR_SUCCESS)return {};
    value.resize(size);return value;
}
int port_from_location(const std::vector<wchar_t>& location) {
    const auto text=upper(std::wstring(location.data()));
    const auto start=text.find(L"PORT_#");if(start==std::wstring::npos)return -1;
    unsigned port=0;size_t cursor=start+6;const auto digits=cursor;
    while(cursor<text.size()&&text[cursor]>=L'0'&&text[cursor]<=L'9') {
        port=port*10+static_cast<unsigned>(text[cursor++]-L'0');if(port>65535)return -1;
    }
    return cursor>digits&&port>0?static_cast<int>(port):-1;
}
}
PnpIdentity inspect_interface_ancestry(std::wstring_view supplied) {
    PnpIdentity result;
    if(supplied.empty()||supplied.size()>32767)return result;
    std::wstring path(supplied);
    const auto start=path.find(L"\\\\?\\");if(start==std::wstring::npos)return result;
    path.erase(0,start);
    DEVPROPTYPE type=0;ULONG bytes=0;
    if(CM_Get_Device_Interface_PropertyW(path.c_str(),&DEVPKEY_Device_InstanceId,&type,nullptr,&bytes,0)!=CR_BUFFER_SMALL||
       !bytes||bytes>65536||bytes%sizeof(wchar_t))return result;
    std::vector<wchar_t> instance(bytes/sizeof(wchar_t)+1,L'\0');
    if(CM_Get_Device_Interface_PropertyW(path.c_str(),&DEVPKEY_Device_InstanceId,&type,reinterpret_cast<PBYTE>(instance.data()),&bytes,0)!=CR_SUCCESS||type!=DEVPROP_TYPE_STRING)return result;
    DEVINST node=0;
    if(CM_Locate_DevNodeW(&node,instance.data(),CM_LOCATE_DEVNODE_NORMAL)!=CR_SUCCESS)return result;
    for(unsigned depth=0;depth<24;++depth) {
        const auto current=node_id(node);if(!current)return result;
        const auto id=upper(*current);
        result.sony_ds4=result.sony_ds4||is_ds4_hardware_id(id);
        result.bluetooth=result.bluetooth||id.starts_with(L"BTHENUM\\")||id.starts_with(L"BTHLEDEVICE\\");
        result.other_virtual=result.other_virtual||id.starts_with(L"ROOT\\VIGEMBUS")||id.starts_with(L"ROOT\\VHID")||
            id.starts_with(L"ROOT\\VIRTUAL")||id.starts_with(L"ROOT\\VIIPER");
        const auto hardware=node_text(node,DEVPKEY_Device_HardwareIds,DEVPROP_TYPE_STRING_LIST);
        if(hardware) {
            for(size_t offset=0;offset<hardware->size()&&(*hardware)[offset];) {
                const auto item=upper(std::wstring(hardware->data()+offset));
                if(is_ds4_hardware_id(item))result.sony_ds4=true;
                if(item==L"ROOT\\USBIP_WIN2\\UDE") {
                    result.usbip=true;result.complete=true;return result;
                }
                offset+=item.size()+1;
            }
        }
        if(result.usbip_port<0&&id.starts_with(L"USB\\VID_")&&id.find(L"&MI_")==std::wstring::npos) {
            if(const auto location=node_text(node,DEVPKEY_Device_LocationInfo,DEVPROP_TYPE_STRING))result.usbip_port=port_from_location(*location);
        }
        if(id==L"HTREE\\ROOT\\0") {result.complete=true;return result;}
        DEVINST parent=0;
        if(CM_Get_Parent(&parent,node,0)!=CR_SUCCESS)return result;
        node=parent;
    }
    return result; // depth exhaustion and missing metadata remain unknown
}
}
