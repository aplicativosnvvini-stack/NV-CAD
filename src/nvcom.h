#pragma once
#include <QtCore>
#include "nvlisp.h"
#include <stdexcept>
#include <vector>
#include <map>
#include <limits>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <oleauto.h>
// Keep legacy Win32 memory-model macros out of CAD geometry code.
#ifdef near
#undef near
#endif
#ifdef far
#undef far
#endif
#ifdef small
#undef small
#endif
#endif
namespace nvcom {
using V=nvlisp::V;using Args=nvlisp::Args;
inline void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
inline QString str(const std::string& s){return QString::fromStdString(s);}
inline V yes(bool b){return b?V::str("T",V::Symbol):V{};}
inline bool isExternal(const V& v){return v.kind==V::Object&&v.text.rfind("COM:",0)==0;}
class Runtime {
#ifdef Q_OS_WIN
 struct Dispatch {IDispatch* ptr=nullptr;QString family;};
 std::map<std::string,Dispatch> handles;quint64 next=0;bool initialized=false;
 static void check(HRESULT hr,QString where){if(FAILED(hr))throw std::runtime_error((where+" (HRESULT 0x"+QString::number(qulonglong(quint32(hr)),16)+")").toStdString());}
 void init(){if(!initialized){HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);check(hr,"COM initialization failed");initialized=true;}}
 Dispatch& get(const V& v){require(isExternal(v),"External COM object expected");auto it=handles.find(v.text);require(it!=handles.end(),"COM object is released or expired");return it->second;}
 V retain(IDispatch* p,QString family){require(p!=nullptr,"Null COM dispatch");require(handles.size()<256,"COM object limit");auto token="COM:"+std::to_string(++next);p->AddRef();try{handles.emplace(token,Dispatch{p,family});}catch(...){p->Release();throw;}return V::str(token,V::Object);}
 struct Var {VARIANT v;Var(){VariantInit(&v);}~Var(){VariantClear(&v);}Var(const Var&)=delete;Var& operator=(const Var&)=delete;};
 struct VarArgs {std::vector<VARIANTARG> values;explicit VarArgs(size_t n):values(n){for(auto& v:values)VariantInit(&v);}~VarArgs(){for(auto& v:values)VariantClear(&v);}};
 struct Ex {EXCEPINFO v{};~Ex(){SysFreeString(v.bstrSource);SysFreeString(v.bstrDescription);SysFreeString(v.bstrHelpFile);}};
 void toVariant(const V& x,VARIANT& v,int depth=0){
  require(depth<16,"COM argument nesting limit");if(x.kind==V::Nil){v.vt=VT_BOOL;v.boolVal=VARIANT_FALSE;return;}if(x.kind==V::Symbol&&x.text=="T"){v.vt=VT_BOOL;v.boolVal=VARIANT_TRUE;return;}
  if(x.kind==V::Number){double n=x.number;if(n>=std::numeric_limits<LONG>::min()&&n<=std::numeric_limits<LONG>::max()&&std::floor(n)==n){v.vt=VT_I4;v.lVal=LONG(n);}else{v.vt=VT_R8;v.dblVal=n;}return;}
  if(x.kind==V::String){QString s=str(x.text);require(s.size()<=1048576,"COM string limit");v.vt=VT_BSTR;v.bstrVal=SysAllocStringLen(reinterpret_cast<const OLECHAR*>(s.utf16()),UINT(s.size()));require(v.bstrVal||s.isEmpty(),"Cannot allocate COM string");return;}
  if(isExternal(x)){v.vt=VT_DISPATCH;v.pdispVal=get(x).ptr;v.pdispVal->AddRef();return;}
  if(x.kind==V::Variant){require(x.items.size()==1,"Invalid COM variant");VARTYPE type=VARTYPE(x.number);if(type==VT_EMPTY||type==VT_NULL){v.vt=type;return;}Var source;toVariant(x.items.front(),source.v,depth+1);if(type==VT_VARIANT||type==source.v.vt){check(VariantCopy(&v,&source.v),"COM variant copy");return;}require(!(type&VT_ARRAY)&&type!=VT_DISPATCH,"Incompatible explicit COM variant type");check(VariantChangeType(&v,&source.v,0,type),"COM variant conversion");return;}
  if(x.kind==V::SafeArray){require(x.items.size()<=100000,"COM array limit");VARTYPE type=VARTYPE(x.number);require(type==VT_I2||type==VT_I4||type==VT_R4||type==VT_R8||type==VT_BSTR||type==VT_BOOL||type==VT_VARIANT,"Unsupported SAFEARRAY type");SAFEARRAYBOUND bounds{ULONG(x.items.size()),LONG(std::stol(x.text))};auto* array=SafeArrayCreate(type,1,&bounds);require(array!=nullptr,"Cannot allocate typed SAFEARRAY");v.vt=VT_ARRAY|type;v.parray=array;for(size_t j=0;j<x.items.size();++j){LONG i=bounds.lLbound+LONG(j);Var source;toVariant(x.items[j],source.v,depth+1);if(type==VT_VARIANT){check(SafeArrayPutElement(array,&i,&source.v),"COM array write");continue;}Var converted;check(VariantChangeType(&converted.v,&source.v,0,type),"COM array element conversion");auto& q=converted.v;void* data=nullptr;switch(type){case VT_I2:data=&q.iVal;break;case VT_I4:data=&q.lVal;break;case VT_R4:data=&q.fltVal;break;case VT_R8:data=&q.dblVal;break;case VT_BSTR:data=q.bstrVal;break;case VT_BOOL:data=&q.boolVal;break;}check(SafeArrayPutElement(array,&i,data),"COM array write");}return;}
  if(x.kind==V::List){require(x.items.size()<=100000,"COM array limit");bool numbers=std::all_of(x.items.begin(),x.items.end(),[](const V& item){return item.kind==V::Number;});VARTYPE type=numbers?VT_R8:VT_VARIANT;SAFEARRAY* array=SafeArrayCreateVector(type,0,ULONG(x.items.size()));require(array!=nullptr,"Cannot allocate COM array");v.vt=VT_ARRAY|type;v.parray=array;for(LONG i=0;i<LONG(x.items.size());++i){if(numbers){double n=x.items[size_t(i)].number;check(SafeArrayPutElement(array,&i,&n),"COM array write");}else{Var item;toVariant(x.items[size_t(i)],item.v,depth+1);check(SafeArrayPutElement(array,&i,&item.v),"COM array write");}}return;}
  throw std::runtime_error("Unsupported COM argument type");
 }
 V fromVariant(VARIANT& raw,QString family,int depth=0){
  require(depth<16,"COM result nesting limit");Var copy;VARIANT* p=&raw;if(raw.vt&VT_BYREF){check(VariantCopyInd(&copy.v,&raw),"Dereference COM result");p=&copy.v;}auto& v=*p;
  if(v.vt&VT_ARRAY){auto* array=v.parray;require(array&&SafeArrayGetDim(array)==1,"Only one-dimensional COM arrays supported");LONG lo=0,hi=-1;check(SafeArrayGetLBound(array,1,&lo),"COM array bound");check(SafeArrayGetUBound(array,1,&hi),"COM array bound");qint64 count=qint64(hi)-lo+1;require(count>=0&&count<=100000,"COM result array limit");Args items;VARTYPE type=v.vt&VT_TYPEMASK;for(qint64 j=0;j<count;++j){LONG i=LONG(qint64(lo)+j);Var item;item.v.vt=type;switch(type){case VT_VARIANT:VariantInit(&item.v);check(SafeArrayGetElement(array,&i,&item.v),"COM array read");break;case VT_R8:check(SafeArrayGetElement(array,&i,&item.v.dblVal),"COM array read");break;case VT_R4:check(SafeArrayGetElement(array,&i,&item.v.fltVal),"COM array read");break;case VT_I2:check(SafeArrayGetElement(array,&i,&item.v.iVal),"COM array read");break;case VT_BOOL:check(SafeArrayGetElement(array,&i,&item.v.boolVal),"COM array read");break;case VT_I4:check(SafeArrayGetElement(array,&i,&item.v.lVal),"COM array read");break;case VT_BSTR:check(SafeArrayGetElement(array,&i,&item.v.bstrVal),"COM array read");break;default:throw std::runtime_error("Unsupported COM array element type");}items.push_back(fromVariant(item.v,family,depth+1));}return V::list(std::move(items));}
  switch(v.vt){
   case VT_EMPTY:case VT_NULL:return {};case VT_BOOL:return yes(v.boolVal!=VARIANT_FALSE);case VT_I1:return V::num(v.cVal);case VT_UI1:return V::num(v.bVal);case VT_I2:return V::num(v.iVal);case VT_UI2:return V::num(v.uiVal);case VT_I4:case VT_INT:return V::num(v.lVal);case VT_UI4:case VT_UINT:return V::num(v.ulVal);case VT_I8:return V::num(double(v.llVal));case VT_UI8:return V::num(double(v.ullVal));case VT_R4:return V::num(v.fltVal);case VT_R8:return V::num(v.dblVal);
   case VT_BSTR:{if(!v.bstrVal)return V::str("");return V::str(QString::fromWCharArray(v.bstrVal,int(SysStringLen(v.bstrVal))).toStdString());}
   case VT_DISPATCH:return v.pdispVal?retain(v.pdispVal,family):V{};
   case VT_UNKNOWN:{if(!v.punkVal)return {};IDispatch* obj=nullptr;check(v.punkVal->QueryInterface(IID_IDispatch,reinterpret_cast<void**>(&obj)),"COM object does not implement IDispatch");try{auto result=retain(obj,family);obj->Release();return result;}catch(...){obj->Release();throw;}}
   default:throw std::runtime_error("Unsupported COM return type");
  }
 }
#endif
public:
 Runtime()=default;Runtime(const Runtime&)=delete;Runtime& operator=(const Runtime&)=delete;
 ~Runtime(){clear();
#ifdef Q_OS_WIN
 if(initialized)CoUninitialize();
#endif
 }
 static QString family(QString program){QString p=program.toLower();if(p=="scripting.dictionary")return "dictionary";if(p=="word.application")return "word";if(p=="excel.application")return "excel";return {};}
 static bool allowed(QString family,QString name,int kind){
  name=name.toUpper();
  if(family=="dictionary"){if(kind==0)return QSet<QString>{"COUNT","ITEM","COMPAREMODE"}.contains(name);if(kind==1)return QSet<QString>{"ITEM","COMPAREMODE"}.contains(name);return QSet<QString>{"ADD","EXISTS","REMOVE","REMOVEALL","KEYS","ITEMS"}.contains(name);}
  if(family=="word"||family=="excel"){
   if(kind==0)return QSet<QString>{"NAME","VERSION","VISIBLE","DOCUMENTS","WORKBOOKS","WORKSHEETS","SHEETS","ACTIVEDOCUMENT","ACTIVEWORKBOOK","ACTIVESHEET","COUNT","ITEM","RANGE","CELLS","CONTENT","TEXT","VALUE","VALUE2","ADDRESS","FONT","BOLD","SIZE","NUMBERFORMAT","PARAGRAPHS","TABLES","ROWS","COLUMNS","SELECTION"}.contains(name);
   if(kind==1)return QSet<QString>{"VISIBLE","TEXT","VALUE","VALUE2","BOLD","SIZE","NUMBERFORMAT","NAME"}.contains(name);
   return QSet<QString>{"ADD","ITEM","RANGE","CELLS","INSERTAFTER","INSERTBEFORE","AUTOFIT","CLOSE","QUIT","SAVEAS","SAVEAS2"}.contains(name);
  }return false;
 }
 V create(QString program,bool attach=false,bool fallback=false){
#ifdef Q_OS_WIN
  auto f=family(program);require(!f.isEmpty(),"COM ProgID not permitted");init();CLSID clsid{};auto name=program.toStdWString();check(CLSIDFromProgID(name.c_str(),&clsid),"COM class is not installed");IDispatch* ptr=nullptr;
  if(attach){IUnknown* unk=nullptr;HRESULT hr=GetActiveObject(clsid,nullptr,&unk);if(SUCCEEDED(hr)){HRESULT q=unk->QueryInterface(IID_IDispatch,reinterpret_cast<void**>(&ptr));unk->Release();check(q,"Active object does not implement IDispatch");}else if(!fallback)check(hr,"No active COM object");}
  if(!ptr)check(CoCreateInstance(clsid,nullptr,CLSCTX_INPROC_SERVER|CLSCTX_LOCAL_SERVER,IID_IDispatch,reinterpret_cast<void**>(&ptr)),"Cannot create COM object");
  try{auto result=retain(ptr,f);ptr->Release();return result;}catch(...){ptr->Release();throw;}
#else
  Q_UNUSED(program);Q_UNUSED(attach);Q_UNUSED(fallback);throw std::runtime_error("Native COM is available on Windows only");
#endif
 }
 V invoke(const V& obj,QString name,int kind,const Args& args){
#ifdef Q_OS_WIN
  auto& entry=get(obj);require(allowed(entry.family,name,kind),"COM operation not permitted by NV-CAD compatibility policy");require(args.size()<=32,"COM argument limit");IDispatch* dispatch=entry.ptr;QString fam=entry.family;auto wide=name.toStdWString();LPOLESTR member=const_cast<LPOLESTR>(wide.c_str());DISPID id=0;check(dispatch->GetIDsOfNames(IID_NULL,&member,1,LOCALE_USER_DEFAULT,&id),"COM member not found: "+name);VarArgs params(args.size());for(size_t i=0;i<args.size();++i)toVariant(args[i],params.values[args.size()-1-i]);DISPID put=DISPID_PROPERTYPUT;DISPPARAMS dp{};dp.rgvarg=params.values.empty()?nullptr:params.values.data();dp.cArgs=UINT(params.values.size());if(kind==1){require(!args.empty(),"COM property assignment requires a value");dp.rgdispidNamedArgs=&put;dp.cNamedArgs=1;}Var result;Ex ex;UINT bad=0;WORD flags=kind==0?DISPATCH_PROPERTYGET:kind==1?DISPATCH_PROPERTYPUT:DISPATCH_METHOD;HRESULT hr=dispatch->Invoke(id,IID_NULL,LOCALE_USER_DEFAULT,flags,&dp,&result.v,&ex.v,&bad);if(FAILED(hr)){if(ex.v.pfnDeferredFillIn)ex.v.pfnDeferredFillIn(&ex.v);QString msg="COM call failed: "+name;if(ex.v.bstrDescription)msg+=" — "+QString::fromWCharArray(ex.v.bstrDescription,int(SysStringLen(ex.v.bstrDescription)));check(hr,msg);}return fromVariant(result.v,fam);
#else
  Q_UNUSED(obj);Q_UNUSED(name);Q_UNUSED(kind);Q_UNUSED(args);throw std::runtime_error("Native COM is available on Windows only");
#endif
 }
 bool available(const V& obj,QString name,int kind){
#ifdef Q_OS_WIN
  auto& e=get(obj);if(!allowed(e.family,name,kind))return false;auto wide=name.toStdWString();LPOLESTR member=const_cast<LPOLESTR>(wide.c_str());DISPID id=0;return SUCCEEDED(e.ptr->GetIDsOfNames(IID_NULL,&member,1,LOCALE_USER_DEFAULT,&id));
#else
  Q_UNUSED(obj);Q_UNUSED(name);Q_UNUSED(kind);return false;
#endif
 }
 bool released(const V& v)const{
#ifdef Q_OS_WIN
  return !isExternal(v)||handles.find(v.text)==handles.end();
#else
  Q_UNUSED(v);return true;
#endif
 }
 void release(const V& v){
#ifdef Q_OS_WIN
  auto it=handles.find(v.text);require(isExternal(v)&&it!=handles.end(),"COM object released or expired");it->second.ptr->Release();handles.erase(it);
#else
  Q_UNUSED(v);throw std::runtime_error("Native COM is available on Windows only");
#endif
 }
 void clear(){
#ifdef Q_OS_WIN
  for(auto& h:handles)h.second.ptr->Release();handles.clear();
#endif
 }
};
}
