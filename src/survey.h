#pragma once
// Included after Canvas. The file uses North, East. Canvas uses East, North.
namespace survey {
inline QString quote(QString s){
 if(s.contains(',')||s.contains('"')||s.contains(';')||s.contains('\t')||s!=s.trimmed())
   return "\""+s.replace("\"","\"\"")+"\"";
 return s;
}
inline QString num(double v){return QString::number(v,'g',QLocale::FloatingPointShortest);}
inline QString record(const Entity& e,QString id){
 return QStringList{quote(id),num(e.p[0].y),num(e.p[0].x),num(e.z),quote(e.description)}.join(',');
}
inline bool fields(QString s,QChar sep,QStringList& out){
 QString v; bool quoted=false,done=false;
 for(qsizetype i=0;i<s.size();++i){
  QChar c=s[i];
  if(quoted){
   if(c!='"')v+=c;
   else if(i+1<s.size()&&s[i+1]=='"'){v+=c;++i;}
   else {quoted=false;done=true;}
  }else if(c==sep){out.append(done?v:v.trimmed());v.clear();done=false;}
  else if(done){if(!c.isSpace())return false;}
  else if(c=='"'){if(!v.trimmed().isEmpty())return false;v.clear();quoted=true;}
  else v+=c;
 }
 out.append(done?v:v.trimmed());return !quoted&&out.size()==5;
}
inline bool parse(QString data,std::vector<Entity>& pts,QString& error){
 int line=0;QChar sep;bool first=true;
 if(data.startsWith(QChar(0xfeff)))data.remove(0,1);
 for(auto s:data.split('\n')){
  ++line;if(s.endsWith('\r'))s.chop(1);if(s.trimmed().isEmpty())continue;
  auto fail=[&](QString why){error=QString("Linha %1 - ").arg(line)+why;return false;};
  QStringList f;
  if(first){
   for(auto c:QString("\t;,")){f.clear();if(fields(s,c,f)){sep=c;break;}}
   if(sep.isNull())return fail("Esperadas 5 colunas: Nome, Norte, Este, Z, Descricao.");
   first=false;
   if(QStringList{"N","NORTE","NORTH","NORTHING","Y"}.contains(f[1].toUpper()) &&
      QStringList{"E","ESTE","LESTE","EAST","EASTING","X"}.contains(f[2].toUpper()))continue;
  }else if(!fields(s,sep,f))return fail("Confira as 5 colunas e o separador.");
  if(f[0].trimmed().isEmpty())return fail("Nome vazio.");
  double v[3];
  for(int i=0;i<3;++i){
   QString a=f[i+1];if(sep!=',')a.replace(',','.');
   bool ok=false;v[i]=a.toDouble(&ok);
   if(!ok||!std::isfinite(v[i]))return fail(QStringList{"Norte","Este","Z"}[i]+" invalido.");
  }
  Entity e{"POINT",{{v[1],v[0]}}};e.z=v[2];e.pointName=f[0];e.description=f[4];pts.push_back(e);
 }
 if(pts.empty()){error="Arquivo sem pontos.";return false;}return true;
}
inline void importPoints(Canvas* cv){
 auto layer=cv->layers.value(cv->currentLayer);
 if(layer.locked||!layer.on||layer.frozen){QMessageBox::warning(cv,"Importar pontos","Escolha uma camada ativa, visivel e desbloqueada.");return;}
 QString path=QFileDialog::getOpenFileName(cv,"Importar pontos - Nome,N,E,Z,Descr",{},"Pontos (*.txt *.csv);;Todos (*)");
 if(path.isEmpty())return;
 QFile file(path);
 auto warn=[&](QString msg){QMessageBox::warning(cv,"Importar pontos",msg);};
 if(!file.open(QIODevice::ReadOnly)){warn(file.errorString());return;}
 QByteArray raw=file.readAll();if(file.error()!=QFileDevice::NoError){warn(file.errorString());return;}
 QString data=QString::fromUtf8(raw);
 if(data.contains(QChar(0xfffd)))data=QString::fromLatin1(raw);
 std::vector<Entity> pts;QString error;
 if(!parse(data,pts,error)){warn(error);return;}
 QSet<QString> names;for(auto& e:cv->entities)if(e.type=="POINT")names.insert(e.pointName);
 int repeats=0;
 for(auto& e:pts){e.layer=cv->currentLayer;if(names.contains(e.pointName))++repeats;names.insert(e.pointName);}
 QDialog dlg(cv);dlg.setWindowTitle("Importar pontos");dlg.resize(740,410);
 auto* box=new QVBoxLayout(&dlg);
 box->addWidget(new QLabel(QString("%1 pontos | Camada: %2 | Nomes repetidos: %3 (todos serao mantidos)").arg(pts.size()).arg(cv->currentLayer).arg(repeats)));
 int n=int(std::min<size_t>(pts.size(),50));
 auto* table=new QTableWidget(n,5);table->setHorizontalHeaderLabels({"Nome","Norte (Y)","Este (X)","Cota (Z)",QString::fromUtf8("Descri\xc3\xa7\xc3\xa3o")});
 for(int i=0;i<n;++i){
  auto& e=pts[i];QStringList cells{e.pointName,num(e.p[0].y),num(e.p[0].x),num(e.z),e.description};
  for(int j=0;j<5;++j)table->setItem(i,j,new QTableWidgetItem(cells[j]));
 }
 table->setEditTriggers(QAbstractItemView::NoEditTriggers);table->resizeColumnsToContents();table->horizontalHeader()->setStretchLastSection(true);box->addWidget(table);
 auto* fit=new QCheckBox("Ajustar zoom ao desenho");fit->setChecked(true);box->addWidget(fit);
 auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);buttons->button(QDialogButtonBox::Ok)->setText("Importar");
 QObject::connect(buttons,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);QObject::connect(buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);box->addWidget(buttons);
 if(dlg.exec()!=QDialog::Accepted)return;
 cv->cancel();cv->snapshot();cv->entities.insert(cv->entities.end(),pts.begin(),pts.end());
 if(fit->isChecked())cv->zoomExtents();cv->notify();cv->say(QString("%1 pontos importados.").arg(pts.size()));
}
inline void exportPoints(Canvas* cv){
 QSet<int> sel;for(int i:cv->selected)sel.insert(i);
 bool only=false;
 if(!sel.isEmpty()){
  QMessageBox ask(QMessageBox::Question,"Exportar pontos","Quais pontos deseja exportar?",QMessageBox::Cancel,cv);
  auto* some=ask.addButton("Selecionados",QMessageBox::AcceptRole);auto* all=ask.addButton("Todos",QMessageBox::ActionRole);ask.exec();
  only=ask.clickedButton()==some;if(!only&&ask.clickedButton()!=all)return;
 }
 QSet<QString> names;std::vector<int> ids;
 for(int i=0;i<int(cv->entities.size());++i){
  auto& e=cv->entities[i];if(e.type!="POINT"||e.p.empty())continue;
  names.insert(e.pointName);if(!only||sel.contains(i))ids.push_back(i);
 }
 if(ids.empty()){QMessageBox::information(cv,"Exportar pontos","Nenhum objeto POINT encontrado.");return;}
 QString filter="Texto (*.txt)";
 QString path=QFileDialog::getSaveFileName(cv,"Exportar Nome,N,E,Z,Descr","pontos","Texto (*.txt);;CSV (*.csv)",&filter);
 if(path.isEmpty())return;
 if(QFileInfo(path).suffix().isEmpty()){
  path+=filter.contains("csv")?".csv":".txt";
  if(QFileInfo::exists(path)&&QMessageBox::question(cv,"Exportar pontos","Substituir "+path+"?",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
 }
 if(!QStringList{"txt","csv"}.contains(QFileInfo(path).suffix().toLower())){QMessageBox::warning(cv,"Exportar pontos","Use .txt ou .csv.");return;}
 QSaveFile file(path);auto fail=[&](){QMessageBox::warning(cv,"Exportar pontos",file.errorString());};
 if(!file.open(QIODevice::WriteOnly)){fail();return;}
 int next=1;
 for(int i:ids){
  auto& e=cv->entities[i];QString id=e.pointName;
  if(id.isEmpty()){do{id=QString::number(next++);}while(names.contains(id));}
  QByteArray bytes=(record(e,id)+"\r\n").toUtf8();
  if(file.write(bytes)!=bytes.size()){fail();return;}
 }
 if(!file.commit()){fail();return;}cv->say(QString("%1 pontos exportados.").arg(ids.size()));
}
inline bool test(){
 std::vector<Entity> pts,copy;QString err;
 if(!parse("N,N,E,Z,DESCR\r\n001,7100000.123456,750000.456,-2.5,\"A,B\"\r\n",pts,err))return false;
 auto& e=pts.front();
 if(e.p[0].x!=750000.456||e.p[0].y!=7100000.123456||e.z!=-2.5||e.pointName!="001"||e.description!="A,B")return false;
 if(!parse(record(e,e.pointName),copy,err)||record(copy[0],copy[0].pointName)!=record(e,e.pointName))return false;
 return parse("A;12,5;10,2;0;",copy,err)&&copy.back().p[0].y==12.5&&!parse("P,,0,1,X",copy,err);
}
}
