#pragma once
// Static inspection only: literal LOAD calls are candidates, never executed.
static QString pluginDependencyReport(const nvcui::Package& pkg,const QString& path){
 QStringList macros;
 std::function<void(const std::vector<nvcui::MenuEntry>&)> gather=[&](const std::vector<nvcui::MenuEntry>& entries){for(const auto& item:entries){if(!item.macro.isEmpty())macros<<item.macro;gather(item.children);}};
 gather(pkg.menus);const int menuMacroCount=macros.size();
 for(const auto& tab:pkg.tabs)for(const auto& panel:tab.panels)for(const auto& item:panel.items)if(!item.macro.isEmpty())macros<<item.macro;
 macros.removeDuplicates();
 const QRegularExpression loadExpr(R"REGEX(\(\s*LOAD\s+"([^"]+)")REGEX",QRegularExpression::CaseInsensitiveOption);
 QSet<QString> dependencies;
 int lisp=0,other=0;
 for(const auto& raw:macros){if(!cuiLispSource(raw).isEmpty())++lisp;else ++other;
  auto it=loadExpr.globalMatch(raw);while(it.hasNext())dependencies.insert(it.next().captured(1));
 }
 QDir base(QFileInfo(path).absolutePath());
 // Inspect only small text sources next to the selected customization; never open a compiled application.
 QStringList startupNotes;
 const auto sources=base.entryList({"*.lsp","*.mnl"},QDir::Files|QDir::NoSymLinks,QDir::Name);
 int seen=0;
 for(const auto& name:sources){if(++seen>50){startupNotes<<"[Source scan limited to 50 files]";break;}
  QFile f(base.filePath(name));if(!f.open(QIODevice::ReadOnly)||f.size()>1024*1024){startupNotes<<name+": not inspected";continue;}
  auto bytes=f.readAll();QString source=QString::fromUtf8(bytes);if(source.contains(QChar::ReplacementCharacter))source=QString::fromLatin1(bytes);
  QStringList local;auto it=loadExpr.globalMatch(source);while(it.hasNext()){auto req=it.next().captured(1);local<<req;dependencies.insert(req);}
  local.removeDuplicates();startupNotes<<name+": "+(local.isEmpty()?QString("no literal LOAD calls"):local.join(", "));
 }
 QStringList requests=dependencies.values();requests.sort(Qt::CaseInsensitive);
 QString report=QString("Customization: %1\nFile: %2\nDistinct macros: %3\nRecognized Lisp sequence syntax: %4\nOther macros (commands or unsupported syntax): %5\nUnresolved CUI references: %6\nPull-down menu command references: %7\n\nAdjacent LSP/MNL source scan (not executed):\n").arg(pkg.label,path).arg(macros.size()).arg(lisp).arg(other).arg(pkg.unresolved).arg(menuMacroCount);
 report+=startupNotes.join('\n')+"\n\nLiteral LOAD dependencies (static estimate):\n";
 int source=0,compiled=0,missing=0,manual=0;
 for(const auto& req:requests){
  QString rel=QDir::cleanPath(QDir::fromNativeSeparators(req));
  if(QFileInfo(rel).isAbsolute()||rel==".."||rel.startsWith("../")||rel.contains(':')){++manual;report+="[CHECK MANUALLY] "+req+"\n";continue;}
  QStringList variants{rel};if(QFileInfo(rel).suffix().isEmpty())variants={rel+".lsp",rel+".fas",rel+".vlx",rel+".vls"};
  QStringList available;for(const auto& v:variants){auto candidate=base.filePath(v);if(QFileInfo(candidate).isFile())available<<v;}QString found=available.isEmpty()?QString():available.first();
  if(found.isEmpty()){++missing;report+="[NOT FOUND in menu folder] "+req+"\n";}
  else if(isLispSource(found)){++source;report+="[SOURCE; not tested] "+found+"\n";}
  else if(QFileInfo(found).suffix().compare("fas",Qt::CaseInsensitive)==0||QFileInfo(found).suffix().compare("vlx",Qt::CaseInsensitive)==0||QFileInfo(found).suffix().compare("vls",Qt::CaseInsensitive)==0){++compiled;report+="[COMPILED; runtime unavailable] "+found+"\n";}
  else{++manual;report+="[CHECK MANUALLY] "+found+"\n";}
  if(available.size()>1)report+="  Alternatives present: "+available.mid(1).join(", ")+"\n";
 }
 report+=QString("\nSource: %1 | Compiled: %2 | Not found: %3 | Manual: %4\n").arg(source).arg(compiled).arg(missing).arg(manual);
 report+="Only literal LOAD expressions in menus and adjacent LSP/MNL files are checked. Comments or dynamic loads may cause false positives or omissions. Nested calls and DLL/API compatibility require separate testing. No plugin code was run.";
 return report;
}
template<class Canvas> static void pluginVerifyDialog(QWidget* w,Canvas* cv){
  if(cv->lispRunning||!cv->command.isEmpty()){cv->say("Finish the active command first.");return;}
  QString path=QFileDialog::getOpenFileName(w,"Verify plugin customization",{},"CAD customization (*.cui *.cuix)");if(path.isEmpty())return;
  QString report;try{report=pluginDependencyReport(nvcui::load(path),path);}catch(const std::exception& e){QMessageBox::warning(w,"Verification failed",QString::fromUtf8(e.what()));return;}
  report+="\n\nNV-CAD isolated runtime checks (no current drawing changes):\n";
  auto check=[&](QString title,QString expression,QString expected){Canvas scratch;QString result;bool ok=scratch.runLisp(expression,false,&result)&&result==expected;report+=(ok?"[PASS] ":"[FAIL] ")+title+" — "+result+"\n";};
  check("AutoLISP arithmetic","(+ 2 3)","5");
  check("Visual LISP string search","(vl-string-search \"CAD\" \"NVCAD\")","2");
  check("CAD object model / ActiveX subset","(vl-load-com) (setq ms (vla-get-modelspace (vla-get-activedocument (vlax-get-acad-object)))) (setq ln (vla-addline ms '(0 0 0) '(3 4 0))) (vlax-get-property ln 'Length)","5");
#ifdef Q_OS_WIN
  check("Windows COM dictionary","(setq d (vlax-create-object \"Scripting.Dictionary\")) (vlax-invoke-method d 'Add \"test\" 19) (vlax-get-property d 'Item \"test\")","19");
#endif
  report+="FAS/VLX/VLS execution: unavailable. Vendor DLL integration: not validated.\nThese checks cover specific supported operations, not full plug-in compatibility.";
  QDialog d(w);d.setWindowTitle("Plugin verification");d.resize(800,560);QVBoxLayout l(&d);QPlainTextEdit out(report);out.setReadOnly(true);l.addWidget(&out);QPushButton copy("Copy report");l.addWidget(&copy);QObject::connect(&copy,&QPushButton::clicked,&d,[&]{QApplication::clipboard()->setText(report);});d.exec();
 }
