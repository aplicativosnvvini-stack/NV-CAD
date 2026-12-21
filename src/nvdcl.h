#pragma once
#include <QtWidgets>
#include <stdexcept>
#include <vector>
#include <functional>
#include <utility>
namespace nvdcl {
struct Node {QString type;QMap<QString,QString> attrs;std::vector<Node> children;};
class Parser {
 QString src;qsizetype at=0;int count=0;
 [[noreturn]] void fail(QString message){throw std::runtime_error(QString("DCL at %1: %2").arg(at).arg(message).toStdString());}
 void skip(){while(at<src.size()){if(src[at].isSpace()){++at;continue;}if(src.mid(at,2)=="//"){while(at<src.size()&&src[at]!='\n')++at;continue;}if(src.mid(at,2)=="/*"){auto end=src.indexOf("*/",at+2);if(end<0)fail("Unclosed comment");at=end+2;continue;}break;}}
 QString token(){skip();if(at>=src.size())return {};QChar c=src[at++];if(c=='"'){QString r;while(at<src.size()){auto x=src[at++];if(x=='"')return r;if(x=='\\'&&at<src.size()){auto y=src[at++];if(y=='n')x='\n';else if(y=='"'||y=='\\')x=y;else{r+=x;x=y;}}r+=x;}fail("Unclosed string");}if(QString(":{}=;").contains(c))return QString(c);QString r(c);while(at<src.size()&&!src[at].isSpace()&&!QString(":{}=;\"").contains(src[at]))r+=src[at++];return r;}
 void expect(QString s){if(token()!=s)fail("Expected "+s);}
 Node node(QString type,int depth){if(depth>32||++count>2000)fail("Dialog complexity limit");Node n{type};expect("{");while(true){QString k=token();if(k.isEmpty())fail("Missing }");if(k=="}")return n;if(k==":"){auto type=token();n.children.push_back(node(type,depth+1));continue;}QString next=token();if(next=="="){auto v=token();n.attrs[k]=v;expect(";");}else if(next==";"){n.children.push_back(Node{k});}else fail("Unsupported tile syntax");}}
public:
 explicit Parser(QString s):src(std::move(s)){}
 QMap<QString,Node> parse(){QMap<QString,Node> out;while(true){auto name=token();if(name.isEmpty())return out;expect(":");auto type=token();if(type!="dialog")fail("Only named dialog definitions are supported");out[name]=node(type,0);auto old=at;if(token()!=";")at=old;}}
};
class Runtime {
 QMap<int,QMap<QString,Node>> files;int next=1;Node spec;bool prepared=false;QDialog* dialog=nullptr;QMap<QString,QWidget*> widgets;QMap<QString,QString> actions,values;QMap<QString,int> modes;QString error;int dialogResult=0;
 static bool flag(const Node& n,QString key){return n.attrs.value(key).toLower()=="true";}
 void trigger(QString key,int reason=1){if(!dialog||!error.isEmpty())return;auto expression=actions.value(key);if(expression.isEmpty())return;try{if(callback)callback(expression,key,values.value(key),reason);}catch(const std::exception& e){error=QString::fromUtf8(e.what());dialog->reject();}}
 void registerTile(const Node& n,QWidget* w,QString def={}){QString key=n.attrs.value("key");if(key.isEmpty())return;if(widgets.contains(key))throw std::runtime_error("Duplicate DCL tile key");widgets[key]=w;if(!values.contains(key))values[key]=n.attrs.value("value",def);if(!actions.contains(key)&&n.attrs.contains("action"))actions[key]=n.attrs["action"];if(!modes.contains(key)&&flag(n,"is_enabled")==false&&n.attrs.contains("is_enabled"))modes[key]=1;apply(key);}
 void apply(QString key){auto* w=widgets.value(key,nullptr);if(!w)return;QSignalBlocker guard(w);QString v=values.value(key);if(auto* e=qobject_cast<QLineEdit*>(w))e->setText(v);else if(auto* t=qobject_cast<QCheckBox*>(w))t->setChecked(v=="1");else if(auto* l=qobject_cast<QLabel*>(w))l->setText(v);if(modes.contains(key)){int mode=modes[key];if(mode==0||mode==1)w->setEnabled(mode==0);else if(mode==2)w->setFocus();else if(mode==3){if(auto* e=qobject_cast<QLineEdit*>(w))e->selectAll();}}}
 void build(const Node& n,QBoxLayout* layout,QWidget* parent){
  auto type=n.type;auto label=n.attrs.value("label");
  if(type=="row"||type=="column"||type=="boxed_row"||type=="boxed_column"){bool row=type.endsWith("row");QWidget* group=type.startsWith("boxed")?static_cast<QWidget*>(new QGroupBox(label,parent)):new QWidget(parent);auto* box=row?static_cast<QBoxLayout*>(new QHBoxLayout(group)):static_cast<QBoxLayout*>(new QVBoxLayout(group));layout->addWidget(group);for(auto& c:n.children)build(c,box,group);return;}
  if(type=="spacer"||type=="spacer_1"){layout->addSpacing(12);return;}
  if(type=="ok_cancel"||type=="ok_only"){Node ok{"button",{{"key","accept"},{"label","OK"},{"is_default","true"}}};build(ok,layout,parent);if(type=="ok_cancel"){Node cancel{"button",{{"key","cancel"},{"label","Cancel"},{"is_cancel","true"}}};build(cancel,layout,parent);}return;}
  if(type=="text"){auto* w=new QLabel(label,parent);w->setTextFormat(Qt::PlainText);layout->addWidget(w);registerTile(n,w,label);return;}
  if(type=="edit_box"){auto* row=new QWidget(parent);auto* line=new QHBoxLayout(row);if(!label.isEmpty()){auto* caption=new QLabel(label,row);caption->setTextFormat(Qt::PlainText);line->addWidget(caption);}auto* w=new QLineEdit(row);line->addWidget(w);layout->addWidget(row);registerTile(n,w);auto key=n.attrs.value("key");QObject::connect(w,&QLineEdit::textChanged,parent,[this,key](QString v){values[key]=v;});QObject::connect(w,&QLineEdit::editingFinished,parent,[this,key]{trigger(key,2);});return;}
  if(type=="toggle"){auto* w=new QCheckBox(label,parent);layout->addWidget(w);registerTile(n,w,"0");auto key=n.attrs.value("key");QObject::connect(w,&QCheckBox::toggled,parent,[this,key](bool on){values[key]=on?"1":"0";trigger(key);});return;}
  if(type=="button"){auto* w=new QPushButton(label,parent);layout->addWidget(w);w->setDefault(flag(n,"is_default"));registerTile(n,w);auto key=n.attrs.value("key");bool cancel=flag(n,"is_cancel")||key=="cancel",accept=key=="accept";QObject::connect(w,&QPushButton::clicked,parent,[this,key,cancel,accept]{if(!actions.value(key).isEmpty())trigger(key);else if(cancel)done(0);else if(accept)done(1);});return;}
  throw std::runtime_error(("Unsupported DCL tile: "+type).toStdString());
 }
 void collect(const Node& n){QString key=n.attrs.value("key");if(!key.isEmpty()){if(values.contains(key))throw std::runtime_error("Duplicate DCL key");values[key]=n.attrs.value("value",n.type=="text"?n.attrs.value("label"):n.type=="toggle"?"0":"");if(n.attrs.contains("action"))actions[key]=n.attrs["action"];}if(n.type=="ok_cancel"||n.type=="ok_only"){values["accept"]="";if(n.type=="ok_cancel")values["cancel"]="";}for(auto& c:n.children)collect(c);}
public:
 std::function<void(QString,QString,QString,int)> callback;
 int load(QString source){if(dialog)throw std::runtime_error("Dialog already active");if(files.size()>=32)throw std::runtime_error("DCL file limit");auto doc=Parser(std::move(source)).parse();if(doc.isEmpty())return -1;int id=next++;files[id]=std::move(doc);return id;}
 bool prepare(QString name,int id){if(dialog)throw std::runtime_error("Nested DCL dialogs are not supported");if(!files.contains(id)||!files[id].contains(name))return false;prepared=false;spec=files[id][name];values.clear();actions.clear();modes.clear();collect(spec);prepared=true;return true;}
 void unload(int id){if(dialog)throw std::runtime_error("Cannot unload an active dialog");files.remove(id);}
 QString get(QString key)const{if(!prepared||!values.contains(key))throw std::runtime_error("Unknown DCL tile");return values.value(key);}
 QString set(QString key,QString value){get(key);values[key]=value;apply(key);return value;}
 void mode(QString key,int m){get(key);if(m<0||m>3)throw std::runtime_error("Only DCL modes 0 through 3 supported");modes[key]=m;apply(key);}
 bool action(QString key,QString expression){if(!prepared||!values.contains(key))return false;actions[key]=expression;return true;}
 void done(int code){if(!dialog)throw std::runtime_error("No active DCL dialog");dialogResult=code;dialog->done(code);}
 int start(QWidget* parent){if(!prepared||dialog)throw std::runtime_error("No prepared DCL dialog");QDialog d(parent);d.setWindowTitle(spec.attrs.value("label","AutoLISP"));QVBoxLayout layout(&d);widgets.clear();error.clear();dialogResult=0;dialog=&d;try{for(auto& n:spec.children)build(n,&layout,&d);d.exec();}catch(...){dialog=nullptr;widgets.clear();prepared=false;throw;}dialog=nullptr;widgets.clear();prepared=false;if(!error.isEmpty())throw std::runtime_error(error.toStdString());return dialogResult;}
 void reset(){if(!dialog){prepared=false;widgets.clear();values.clear();actions.clear();modes.clear();}}
};
}
