#pragma once
#include <QtWidgets>
#include <QXmlStreamReader>
#include <stdexcept>
#include <vector>
#include <functional>
namespace nvcui {
struct Item {QString label,macro;};
struct Panel {QString label;QList<Item> items;};
struct Tab {QString label;QList<Panel> panels;};
struct MenuEntry {QString label,macro;bool separator=false;std::vector<MenuEntry> children;};
struct Package {QString label;QList<Tab> tabs;int unresolved=0;std::vector<MenuEntry> menus;};
struct Element {QString name,text;QMap<QString,QString> attrs;std::vector<Element> children;
 QString attr(QString name)const{return attrs.value(name);}
 QString childText(QString name)const{for(auto& e:children)if(e.name==name)return e.text.trimmed();return {};}
};
inline Element readNode(QXmlStreamReader& xml,int depth,int& count){
 if(depth>64||++count>60000)throw std::runtime_error("CUI XML complexity limit");Element n;n.name=xml.name().toString();for(auto a:xml.attributes())n.attrs[a.name().toString()]=a.value().toString();
 while(!xml.atEnd()){auto t=xml.readNext();if(t==QXmlStreamReader::StartElement)n.children.push_back(readNode(xml,depth+1,count));else if(t==QXmlStreamReader::EndElement)return n;else if(t==QXmlStreamReader::Characters)n.text+=xml.text().toString();else if(t==QXmlStreamReader::DTD||t==QXmlStreamReader::EntityReference)throw std::runtime_error("External XML declarations are not allowed");}
 throw std::runtime_error("Incomplete CUI XML");
}
inline Element readXml(QByteArray bytes){
 if(bytes.size()>8*1024*1024)throw std::runtime_error("CUI XML size limit");QXmlStreamReader xml(bytes);int count=0;Element root;bool found=false;while(!xml.atEnd()){auto token=xml.readNext();if(token==QXmlStreamReader::DTD||token==QXmlStreamReader::EntityReference)throw std::runtime_error("External XML declarations are not allowed");if(token==QXmlStreamReader::StartElement){if(found)throw std::runtime_error("Multiple CUI roots");root=readNode(xml,0,count);found=true;}}if(xml.hasError()||!found)throw std::runtime_error("Invalid CUI XML");return root;
}
inline void find(const Element& e,const QString& name,QList<const Element*>& out){if(e.name==name)out.append(&e);for(auto& c:e.children)find(c,name,out);}
inline QString title(const Element& e,QString fallback){auto s=e.attr("Text");if(s.isEmpty())s=e.childText("Name");if(s.isEmpty())s=e.attr("Name");return s.isEmpty()?fallback:s;}
inline Package parse(const QList<QByteArray>& parts,QString fallback){
 QList<Element> roots;for(auto& part:parts)if(!part.isEmpty())roots.append(readXml(part));Package pkg;pkg.label=fallback;QMap<QString,Item> macros;QMap<QString,Panel> panels;QList<const Element*> tabs,panelsRaw,toolbarRaw,popRaw;
 for(auto& root:roots){QList<const Element*> group;find(root,"MenuGroup",group);for(auto* g:group){auto label=g->attr("DisplayName");if(label.isEmpty())label=g->attr("Name");if(!label.isEmpty())pkg.label=label;}
 QList<const Element*> entries;find(root,"MenuMacro",entries);for(auto* e:entries){QString id=e->attr("UID");QList<const Element*> commands;find(*e,"Command",commands);if(id.isEmpty()||commands.isEmpty())continue;QString command=commands.first()->text.trimmed();QList<const Element*> defs;find(*e,"Macro",defs);QString label=defs.isEmpty()?id:title(*defs.first(),id);if(!command.isEmpty())macros[id]={label,command};}
 find(root,"RibbonTabSource",tabs);find(root,"RibbonPanelSource",panelsRaw);find(root,"Toolbar",toolbarRaw);find(root,"PopMenu",popRaw);}
// Pull-down menus preserve the CUI order, separators and referenced submenus.
 QMap<QString,const Element*> popById;QSet<QString> referenced;
 for(auto* p:popRaw){auto id=p->attr("UID");if(!id.isEmpty())popById[id]=p;QList<const Element*> refs;find(*p,"PopMenuRef",refs);for(auto* ref:refs)referenced.insert(ref->attr("pUID"));}
 int expanded=0;QSet<const Element*> active;
 std::function<MenuEntry(const Element&,int)> expand=[&](const Element& p,int depth)->MenuEntry{
  if(depth>24||active.contains(&p)||++expanded>4000)throw std::runtime_error("CUI pull-down menu complexity limit");
  active.insert(&p);MenuEntry node{title(p,"Menu"),{},false,{}};
  for(auto& e:p.children){
   if(e.name=="PopMenuRef"){auto id=e.attr("pUID");if(!popById.contains(id)){++pkg.unresolved;continue;}auto sub=expand(*popById[id],depth+1);if(!sub.children.empty())node.children.push_back(std::move(sub));continue;}
   if(e.name!="PopMenuItem")continue;if(++expanded>4000)throw std::runtime_error("CUI pull-down menu complexity limit");
   if(e.attr("IsSeparator").compare("true",Qt::CaseInsensitive)==0||e.attr("IsSeparator")=="1"){node.children.push_back({{}, {},true,{}});continue;}
   QString label=e.childText("NameRef");QList<const Element*> refs;find(e,"MacroRef",refs);auto id=refs.isEmpty()?e.attr("MenuMacroID"):refs.first()->attr("MenuMacroID");
   if(!macros.contains(id)){++pkg.unresolved;if(!label.isEmpty())node.children.push_back({label,{},false,{}});continue;}
   auto item=macros[id];if(label.isEmpty())label=title(e,item.label);node.children.push_back({label,item.macro,false,{}});
  }
  active.remove(&p);return node;
 };
 for(auto* p:popRaw)if(!referenced.contains(p->attr("UID"))){auto node=expand(*p,0);if(!node.children.empty())pkg.menus.push_back(std::move(node));}
 
 for(auto* e:panelsRaw){Panel p{title(*e,"Panel"),{}};QList<const Element*> buttons;find(*e,"RibbonCommandButton",buttons);for(auto* b:buttons){auto id=b->attr("MenuMacroID");if(!macros.contains(id)){++pkg.unresolved;continue;}auto value=macros[id];value.label=title(*b,value.label);p.items.append(value);}if(!e->attr("UID").isEmpty())panels[e->attr("UID")]=p;}
 QSet<QString> used;for(auto* e:tabs){Tab t{title(*e,pkg.label),{}};QList<const Element*> refs;find(*e,"RibbonPanelSourceReference",refs);for(auto* r:refs){auto id=r->attr("PanelId");if(!panels.contains(id)){++pkg.unresolved;continue;}if(!panels[id].items.isEmpty()){t.panels.append(panels[id]);used.insert(id);}}if(!t.panels.isEmpty())pkg.tabs.append(t);}
 Tab extras{pkg.label,{}};for(auto it=panels.begin();it!=panels.end();++it)if(!used.contains(it.key())&&!it.value().items.isEmpty())extras.panels.append(it.value());
 for(auto* e:toolbarRaw){Panel p{title(*e,"Toolbar"),{}};QList<const Element*> buttons;find(*e,"ToolbarButton",buttons);for(auto* b:buttons){auto id=b->attr("MenuMacroID");if(id.isEmpty())id=b->childText("MenuMacroID");if(!macros.contains(id)){++pkg.unresolved;continue;}auto value=macros[id];value.label=title(*b,value.label);p.items.append(value);}if(!p.items.isEmpty())extras.panels.append(p);}
 if(!extras.panels.isEmpty())pkg.tabs.append(extras);
 if(pkg.tabs.isEmpty()&&pkg.menus.empty()&&!macros.isEmpty()){Panel p{"Commands",{}};for(auto i:macros)p.items.append(i);pkg.tabs.append(Tab{pkg.label,{p}});}
 if(pkg.tabs.isEmpty()&&pkg.menus.empty())throw std::runtime_error("No supported CUI commands or menus found");
 int buttons=0;for(auto& t:pkg.tabs)for(auto& p:t.panels)buttons+=p.items.size();if(buttons>2000||pkg.tabs.size()>100)throw std::runtime_error("CUI interface size limit");return pkg;
}
inline QByteArray archiveCommand(QString program,QStringList args,bool required=true){
 QProcess p;p.setProcessChannelMode(QProcess::SeparateChannels);p.start(program,args);if(!p.waitForStarted(3000))throw std::runtime_error("Unable to start archive reader");QElapsedTimer timer;timer.start();QByteArray bytes;while(p.state()!=QProcess::NotRunning){p.waitForReadyRead(100);bytes+=p.readAllStandardOutput();p.readAllStandardError();if(bytes.size()>8*1024*1024||timer.elapsed()>15000){p.kill();p.waitForFinished(1000);throw std::runtime_error("Archive reader limit exceeded");}}bytes+=p.readAllStandardOutput();if(bytes.size()>8*1024*1024)throw std::runtime_error("Archive output limit");if(p.exitStatus()!=QProcess::NormalExit||p.exitCode()!=0){if(required)throw std::runtime_error("Unable to read CUIX archive");return {};}return bytes;
}
inline QString windowsTar(){
#ifdef Q_OS_WIN
 QString path=QDir(qEnvironmentVariable("SystemRoot","C:/Windows")).filePath("System32/tar.exe");return QFileInfo::exists(path)?path:QString();
#else
 return QStandardPaths::findExecutable("bsdtar");
#endif
}
inline Package load(QString path){
 QFileInfo info(path);if(!info.isFile()||info.size()>64*1024*1024)throw std::runtime_error("CUI file unavailable or too large");path=info.absoluteFilePath();auto ext=info.suffix().toLower();QList<QByteArray> parts;
 if(ext=="cui"){QFile f(path);if(!f.open(QIODevice::ReadOnly)||f.size()>8*1024*1024)throw std::runtime_error("Cannot read CUI XML");parts.append(f.readAll());}
 else if(ext=="cuix"){
  QString tar=windowsTar();QString unzip;
#ifndef Q_OS_WIN
  if(tar.isEmpty())unzip=QStandardPaths::findExecutable("unzip");
#endif
  if(tar.isEmpty()&&unzip.isEmpty())throw std::runtime_error("CUIX requires the system ZIP archive reader");
  auto listing=tar.isEmpty()?archiveCommand(unzip,{"-Z1",path}):archiveCommand(tar,{"-tf",path});auto entries=QString::fromUtf8(listing).split('\n');
  for(auto name:QStringList{"MenuGroup.cui","RibbonRoot.cui","ToolbarRoot.cui","PopMenuRoot.cui"}){QString entry;for(auto raw:entries){if(raw.endsWith('\r'))raw.chop(1);if(raw==name||raw=="./"+name){if(!entry.isEmpty())throw std::runtime_error("Duplicate CUIX entry");entry=raw;}}if(!entry.isEmpty())parts.append(tar.isEmpty()?archiveCommand(unzip,{"-p",path,entry}):archiveCommand(tar,{"-xOf",path,entry}));}
 }else throw std::runtime_error("Expected CUI or CUIX file");
 return parse(parts,info.completeBaseName());
}
inline QString simpleMacro(QString macro){macro=macro.trimmed();while(macro.startsWith("^C",Qt::CaseInsensitive))macro.remove(0,2);macro=macro.trimmed();while(macro.endsWith(';'))macro.chop(1);return macro.trimmed();}
}
