#pragma once
// Included after Canvas is defined.
namespace nvplot {
struct PenRule {QString color; double weight=0; int screening=100;};
using PenTable=QMap<QString,PenRule>;
struct Config {
 QSizeF paper{594,420}; double margin=10, denominator=250, unit=1000, offsetX=0,offsetY=0;
 bool fit=true,center=true,weights=true,transparency=false,styles=true,upside=false,stamp=false,save=true;
 int area=0,style=0,dpi=300,copies=1; QString printer; QRectF window,viewport{0,0,1,1}; PenTable pens;
};
inline QJsonObject encodePens(const PenTable& table){
 QJsonObject out;for(auto it=table.cbegin();it!=table.cend();++it)out[it.key()]=QJsonObject{{"color",it.value().color},{"weight",it.value().weight},{"screening",it.value().screening}};return out;
}
inline bool decodePens(const QJsonObject& obj,PenTable& table){
 if(obj.size()>10000)return false;PenTable next;
 for(auto it=obj.constBegin();it!=obj.constEnd();++it){if(it.key().isEmpty()||!it.value().isObject())return false;auto r=it.value().toObject();QString color=r.value("color").toString();double wt=r.value("weight").toDouble(-1);int sc=r.value("screening").toInt(-1);if((!color.isEmpty()&&!QColor(color).isValid())||wt<0||wt>10||sc<0||sc>100)return false;next[it.key()]={color,wt,sc};}table=next;return true;
}
inline QVariantMap encodeProfile(const Config& c){
 return {{"width",c.paper.width()},{"height",c.paper.height()},{"margin",c.margin},{"denominator",c.denominator},{"unit",c.unit},{"offsetX",c.offsetX},{"offsetY",c.offsetY},{"fit",c.fit},{"center",c.center},{"weights",c.weights},{"transparency",c.transparency},{"styles",c.styles},{"upside",c.upside},{"stamp",c.stamp},{"area",c.area},{"style",c.style},{"dpi",c.dpi},{"copies",c.copies},{"printer",c.printer},{"pens",QJsonDocument(encodePens(c.pens)).toJson(QJsonDocument::Compact)}};
}
inline Config decodeProfile(const QVariantMap& v,Config c){
 auto num=[&](QString k,double old,double lo,double hi){bool ok=false;double d=v.value(k,old).toDouble(&ok);return ok&&std::isfinite(d)?std::clamp(d,lo,hi):old;};
 auto flag=[&](QString k,bool old){return v.value(k,old).toBool();};
 c.paper={num("width",c.paper.width(),20,5000),num("height",c.paper.height(),20,5000)};c.margin=num("margin",c.margin,0,100);c.denominator=num("denominator",c.denominator,.0001,1e9);c.unit=num("unit",c.unit,.000001,1e12);c.offsetX=num("offsetX",c.offsetX,-5000,5000);c.offsetY=num("offsetY",c.offsetY,-5000,5000);
 c.fit=flag("fit",c.fit);c.center=flag("center",c.center);c.weights=flag("weights",c.weights);c.transparency=flag("transparency",c.transparency);c.styles=flag("styles",c.styles);c.upside=flag("upside",c.upside);c.stamp=flag("stamp",c.stamp);c.area=int(num("area",c.area,0,3));c.style=int(num("style",c.style,0,3));c.dpi=int(num("dpi",c.dpi,150,1200));c.copies=int(num("copies",c.copies,1,99));c.printer=v.value("printer",c.printer).toString();if(v.contains("pens")){auto doc=QJsonDocument::fromJson(v.value("pens").toByteArray());if(doc.isObject())decodePens(doc.object(),c.pens);}return c;
}
inline QColor penColor(QColor color,const Config&c,const PenRule&r){
 if(c.styles&&c.style==1)color=Qt::black;else if(c.styles&&c.style==2){int gray=qGray(color.rgb());color=QColor(gray,gray,gray);}
 else if(c.styles&&c.style==3){if(!r.color.isEmpty())color=QColor(r.color);double f=r.screening/100.;color=QColor(qRound(255-(255-color.red())*f),qRound(255-(255-color.green())*f),qRound(255-(255-color.blue())*f));}
 return color;
}
inline bool editPens(QWidget*parent,const Canvas&cv,PenTable&table){
 QDialog d(parent);d.setWindowTitle("NV-CAD | Layer plot styles");d.resize(660,450);auto*l=new QVBoxLayout(&d);auto*hint=new QLabel("Set output color, physical lineweight and screening for each layer. Blank color / zero weight keeps the drawing property.");hint->setWordWrap(true);l->addWidget(hint);
 auto*grid=new QTableWidget(0,4);grid->setHorizontalHeaderLabels({"Layer","Color (#RRGGBB)","Weight (mm)","Screening (%)"});grid->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);l->addWidget(grid,1);
 auto fill=[&](const PenTable& t){grid->setRowCount(0);QStringList names=cv.layers.keys();for(auto it=t.cbegin();it!=t.cend();++it)if(!names.contains(it.key()))names.append(it.key());for(const auto& name:names){int i=grid->rowCount();grid->insertRow(i);auto*label=new QTableWidgetItem(name);label->setFlags(label->flags()&~Qt::ItemIsEditable);grid->setItem(i,0,label);auto r=t.value(name);grid->setItem(i,1,new QTableWidgetItem(r.color));auto*w=new QDoubleSpinBox;w->setDecimals(3);w->setRange(0,10);w->setSingleStep(.05);w->setValue(r.weight);grid->setCellWidget(i,2,w);auto*s=new QSpinBox;s->setRange(0,100);s->setValue(r.screening);grid->setCellWidget(i,3,s);}};
 auto collect=[&](PenTable& out){PenTable t;for(int i=0;i<grid->rowCount();++i){QString color=grid->item(i,1)->text().trimmed();QColor c(color);if(!color.isEmpty()&&!c.isValid()){QMessageBox::warning(&d,"Plot style","Invalid color in layer "+grid->item(i,0)->text()+". Use #RRGGBB or leave blank.");return false;}if(!color.isEmpty())color=c.name();double w=static_cast<QDoubleSpinBox*>(grid->cellWidget(i,2))->value();int s=static_cast<QSpinBox*>(grid->cellWidget(i,3))->value();if(!color.isEmpty()||w>0||s!=100)t[grid->item(i,0)->text()]={color,w,s};}out=t;return true;};
 fill(table);auto*bar=new QHBoxLayout;auto*importBtn=new QPushButton("Import NV styles…");auto*exporter=new QPushButton("Export NV styles…");auto*reset=new QPushButton("Reset");bar->addWidget(importBtn);bar->addWidget(exporter);bar->addWidget(reset);bar->addStretch();l->addLayout(bar);
 QObject::connect(importBtn,&QPushButton::clicked,&d,[&]{QString path=QFileDialog::getOpenFileName(&d,"Import NV plot styles",{},"NV plot styles (*.nvplot.json);;JSON (*.json)");if(path.isEmpty())return;QFile f(path);if(!f.open(QIODevice::ReadOnly)||f.size()>4*1024*1024){QMessageBox::warning(&d,"Plot style","Cannot read style file.");return;}auto doc=QJsonDocument::fromJson(f.readAll());auto obj=doc.object();PenTable t;if(obj.value("format").toString()!="NV-CAD-plot-style-1"||!obj.value("layers").isObject()||!decodePens(obj.value("layers").toObject(),t)){QMessageBox::warning(&d,"Plot style","Invalid NV style file. CTB/STB files are not supported.");return;}fill(t);});
 QObject::connect(exporter,&QPushButton::clicked,&d,[&]{PenTable t;if(!collect(t))return;QString path=QFileDialog::getSaveFileName(&d,"Export NV plot styles",{},"NV plot styles (*.nvplot.json)");if(path.isEmpty())return;if(!path.endsWith(".json",Qt::CaseInsensitive))path+=".nvplot.json";QSaveFile f(path);auto bytes=QJsonDocument(QJsonObject{{"format","NV-CAD-plot-style-1"},{"layers",encodePens(t)}}).toJson();if(!f.open(QIODevice::WriteOnly)||f.write(bytes)!=bytes.size()||!f.commit())QMessageBox::warning(&d,"Plot style","Cannot write style file.");});
 QObject::connect(reset,&QPushButton::clicked,&d,[&]{fill(PenTable{});});auto*buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);l->addWidget(buttons);QObject::connect(buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);QObject::connect(buttons,&QDialogButtonBox::accepted,&d,[&]{PenTable t;if(collect(t)){table=t;d.accept();}});return d.exec()==QDialog::Accepted;
}
inline double unitMm(int u){switch(u){case 1:return 25.4;case 2:return 304.8;case 3:return 1609344;case 4:return 1;case 5:return 10;case 7:return 1000000;case 10:return 914.4;case 14:return 100;default:return 1000;}}
inline QRectF bounds(const Canvas& cv){
 double l=1e100,r=-1e100,b=l,t=r;
 auto add=[&](Point p){if(std::isfinite(p.x)&&std::isfinite(p.y)){l=std::min(l,p.x);r=std::max(r,p.x);b=std::min(b,p.y);t=std::max(t,p.y);}};
 std::function<void(const Entity&)> one=[&](const Entity&e){
 if(cv.isDimension(e)){for(const auto& p:cv.dimensionParts(e))one(p);return;}
 for(auto p:e.p)add(p);
 for(auto s:cv.pieces(e))if(s.round)for(int i=0;i<4;++i){double a=i*Canvas::pi/2;auto q=s.o+Point{s.r*std::cos(a),s.r*std::sin(a)};if(cv.within(s,q))add(q);}
 if((e.type=="TEXT"||e.type=="MTEXT")&&!e.p.empty()){double h=std::max(0.,e.textHeight),w=h*std::max(1.,double(e.text.size()))*.75;for(Point p:std::vector<Point>{{0,-h},{w,-h},{w,h},{0,h}})add(e.p[0]+nv::rotate(p,{0,0},e.textAngle*Canvas::pi/180));}
 };
 for(const auto&e:cv.entities)if(cv.visible(e)&&cv.layers.value(e.layer).plot)one(e);
 if(l>r||b>t)return QRectF(-.5,-.5,1,1);
 if(r-l<1e-9){l-=.5;r+=.5;}if(t-b<1e-9){b-=.5;t+=.5;}return QRectF(l,b,r-l,t-b);
}
inline QRectF world(const Canvas&cv,const Config&c){
 if(c.area==2&&c.window.isValid())return c.window;
 if(c.area==1&&cv.width()>0&&cv.height()>0){auto a=cv.world(QPointF(0,0)),b=cv.world(QPointF(cv.width(),cv.height()));return QRectF(QPointF(a.x,a.y),QPointF(b.x,b.y)).normalized();}
 return bounds(cv);
}
struct Plan{QRectF source,clip,target;double scale;};
inline Plan plan(const Canvas&cv,const Config&c){
 QRectF clip(c.margin,c.margin,c.paper.width()-2*c.margin,c.paper.height()-2*c.margin);
 if(c.area==3)clip=clip.intersected(QRectF(c.viewport.x()*c.paper.width(),c.viewport.y()*c.paper.height(),c.viewport.width()*c.paper.width(),c.viewport.height()*c.paper.height()));
 QRectF src=world(cv,c);
 double factor=c.fit?std::min(clip.width()/src.width(),clip.height()/src.height()):c.unit/c.denominator;
 factor=std::max(1e-14,factor);QSizeF size(src.width()*factor,src.height()*factor);
 QPointF pos=c.center?clip.center()-QPointF(size.width()/2,size.height()/2):QPointF(clip.left()+c.offsetX,clip.bottom()-c.offsetY-size.height());
 return {src,clip,QRectF(pos,size),factor};
}
inline void render(QPainter&p,const Canvas&cv,const Config&c,QRectF page,bool guides=false){
 p.save();p.translate(page.topLeft());p.scale(page.width()/c.paper.width(),page.height()/c.paper.height());p.fillRect(QRectF(QPointF(),c.paper),Qt::white);
 if(c.upside){p.translate(c.paper.width(),c.paper.height());p.rotate(180);}
 auto m=plan(cv,c);if(!m.clip.isValid()){p.restore();return;}
 if(guides){p.setPen(QPen(QColor("#a1a1aa"),.18,Qt::DashLine));p.drawRect(m.clip);}
 p.save();p.setClipRect(m.clip);if(c.area==2||c.area==1)p.setClipRect(m.target,Qt::IntersectClip);
 // Render with a fixed logical resolution for consistent vector PDF and previews.
 constexpr double n=10;
 Canvas draw;draw.resize(1000,1000);draw.pointRelative=false;draw.pointStyle=cv.pointStyle;draw.pointSize=cv.pointSize;draw.layers=cv.layers;
 draw.origin={m.source.center().x(),m.source.center().y()};draw.zoom=m.scale*n;
 p.translate(m.target.center());p.scale(1/n,1/n);p.translate(-500,-500);
 for(const auto&e:cv.entities){auto layer=cv.layers.value(e.layer);if(!cv.visible(e)||!layer.plot)continue;
 QColor color=e.ownColor.isValid()?e.ownColor:layer.color;if(color.lightness()>220)color=Qt::black;
 auto rule=c.pens.value(e.layer);color=penColor(color,c,rule);
 color.setAlphaF(c.transparency?1-std::clamp(e.ownTransparency<0?layer.transparency:e.ownTransparency,0,90)/100.:1);
 QString lt=e.ownLinetype.isEmpty()?layer.linetype:e.ownLinetype;
 Qt::PenStyle ps=lt=="Dashed"?Qt::DashLine:lt=="Dotted"?Qt::DotLine:lt=="Center"?Qt::DashDotLine:Qt::SolidLine;
 double w=c.weights?std::max(.01,e.ownWeight<0?(layer.weight>0?layer.weight:.15):e.ownWeight):.1;
 if(c.styles&&c.style==3&&c.weights&&rule.weight>0)w=rule.weight;
 QPen pen(color,w*n,ps,Qt::RoundCap,Qt::RoundJoin);if(ps!=Qt::SolidLine){auto pattern=pen.dashPattern();for(auto&d:pattern)d*=std::max(.01,e.linetypeScale);pen.setDashPattern(pattern);}p.setPen(pen);draw.drawEntity(p,e);
 }p.restore();
 if(c.stamp){p.setPen(Qt::black);QFont f=p.font();f.setPixelSize(2);p.setFont(f);p.drawText(QPointF(c.margin,c.paper.height()-2),QFileInfo(cv.documentPath).fileName()+" | "+QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm"));}
 p.restore();
}
class Preview:public QWidget{
 const Canvas&cv;public:Config cfg;bool picking=false;QRubberBand*band=nullptr;QPoint first;std::function<void(QRectF)> chosen;
 Preview(const Canvas&c,QWidget*parent=nullptr):QWidget(parent),cv(c){setMinimumSize(320,300);band=new QRubberBand(QRubberBand::Rectangle,this);}
 QRectF page()const{QSizeF s=cfg.paper;s.scale(QSizeF(width()-24,height()-24),Qt::KeepAspectRatio);return QRectF((width()-s.width())/2,(height()-s.height())/2,s.width(),s.height());}
 void paintEvent(QPaintEvent*)override{QPainter p(this);p.fillRect(rect(),QColor("#373d46"));p.setRenderHint(QPainter::Antialiasing);nvplot::render(p,cv,cfg,page(),!picking);}
 void mousePressEvent(QMouseEvent*e)override{if(picking&&e->button()==Qt::LeftButton){first=e->position().toPoint();band->setGeometry(QRect(first,QSize()));band->show();}}
 void mouseMoveEvent(QMouseEvent*e)override{if(picking&&band->isVisible())band->setGeometry(QRect(first,e->position().toPoint()).normalized());}
 void mouseReleaseEvent(QMouseEvent*e)override{if(!picking||!band->isVisible())return;band->hide();QRectF box=QRectF(QRect(first,e->position().toPoint()).normalized()).intersected(page());if(box.width()<3||box.height()<3)return;auto m=plan(cv,cfg);auto t=page();auto toWorld=[&](QPointF pt){QPointF mm((pt.x()-t.x())*cfg.paper.width()/t.width(),(pt.y()-t.y())*cfg.paper.height()/t.height());return QPointF(m.source.left()+(mm.x()-m.target.left())/m.scale,m.source.bottom()-(mm.y()-m.target.top())/m.scale);};if(chosen)chosen(QRectF(toWorld(box.topLeft()),toWorld(box.bottomRight())).normalized());}
};
inline bool pdfFile(const QString&path,const Canvas&cv,const Config&c){
 QSaveFile file(path);if(!file.open(QIODevice::WriteOnly))return false;
 {QPdfWriter pdf(&file);pdf.setResolution(c.dpi);pdf.setPageSize(QPageSize(c.paper,QPageSize::Millimeter,"NV-CAD custom",QPageSize::ExactMatch));pdf.setPageMargins(QMarginsF(0,0,0,0));QPainter p(&pdf);if(!p.isActive())return false;p.setRenderHint(QPainter::Antialiasing);render(p,cv,c,QRectF(0,0,pdf.width(),pdf.height()));if(!p.end())return false;}return file.commit();
}
inline bool print(QWidget*parent,const Canvas&cv,const Config&c){
 if(c.printer.isEmpty()){QString path=QFileDialog::getSaveFileName(parent,"Plot PDF",{},"PDF (*.pdf)");if(path.isEmpty())return false;if(!path.endsWith(".pdf",Qt::CaseInsensitive))path+=".pdf";if(!pdfFile(path,cv,c)){QMessageBox::warning(parent,"Plot","Cannot write PDF.");return false;}return true;}
 QPrinter printer(QPrinter::HighResolution);printer.setPrinterName(c.printer);printer.setResolution(c.dpi);printer.setCopyCount(c.copies);printer.setFullPage(true);
 if(!printer.setPageSize(QPageSize(c.paper,QPageSize::Millimeter,"NV-CAD custom",QPageSize::ExactMatch))){QMessageBox::warning(parent,"Plot","Printer does not support the selected paper size.");return false;}
 QSizeF actual=printer.pageLayout().fullRect(QPageLayout::Millimeter).size();if(std::abs(actual.width()-c.paper.width())>1||std::abs(actual.height()-c.paper.height())>1){QMessageBox::warning(parent,"Plot","Printer changed the paper size. Select a supported paper / orientation.");return false;}
 QPainter p(&printer);if(!p.isActive()){QMessageBox::warning(parent,"Plot","Cannot start printer.");return false;}p.setRenderHint(QPainter::Antialiasing);render(p,cv,c,QRectF(0,0,printer.width(),printer.height()));return p.end();
}
inline bool dialog(QWidget*parent,const Canvas&cv,Config&cfg){
 QDialog d(parent);d.setWindowTitle("NV-CAD | Plot setup");d.resize(1060,680);auto*root=new QVBoxLayout(&d);auto*split=new QHBoxLayout;root->addLayout(split,1);auto*controls=new QWidget;auto*forms=new QVBoxLayout(controls);auto*scroll=new QScrollArea;scroll->setWidget(controls);scroll->setWidgetResizable(true);scroll->setMinimumWidth(445);split->addWidget(scroll,1);
 auto*right=new QVBoxLayout;split->addLayout(right,1);auto*preview=new Preview(cv);right->addWidget(new QLabel("Live sheet preview"));right->addWidget(preview,1);auto*status=new QLabel;status->setWordWrap(true);right->addWidget(status);
 auto group=[&](QString title){auto*g=new QGroupBox(title);forms->addWidget(g);return new QFormLayout(g);};
 auto combo=[&](QFormLayout*f,QString name,QStringList items,int index){auto*b=new QComboBox;b->addItems(items);b->setCurrentIndex(index);f->addRow(name,b);return b;};
 auto spin=[&](QFormLayout*f,QString name,double v,double lo,double hi,int decimals=2){auto*b=new QDoubleSpinBox;b->setDecimals(decimals);b->setRange(lo,hi);b->setValue(v);f->addRow(name,b);return b;};
 auto check=[&](QFormLayout*f,QString name,bool v){auto*b=new QCheckBox(name);b->setChecked(v);f->addRow(b);return b;};
 auto*profilesGroup=group("Named page setup");QSettings settings("NV","NV-CAD");QVariantMap profiles=settings.value("plot/namedProfilesV1").toMap();auto*profile=combo(profilesGroup,"Preset",{"Current settings"},0);profile->addItems(profiles.keys());auto*presets=new QWidget;auto*pr=new QHBoxLayout(presets);pr->setContentsMargins(0,0,0,0);auto*loadProfile=new QPushButton("Load");auto*saveProfile=new QPushButton("Save as…");auto*deleteProfile=new QPushButton("Delete");for(auto*b:{loadProfile,saveProfile,deleteProfile})pr->addWidget(b);profilesGroup->addRow(presets);profilesGroup->addRow(new QLabel("Presets keep paper, scale and styles; window stays with the current drawing."));
 auto*f=group("Output");
 auto*device=combo(f,"Printer / plotter",{"PDF (vector)"},0);device->setItemData(0,QString());for(const auto&name:QPrinterInfo::availablePrinterNames())device->addItem(name,name);int deviceIndex=device->findData(cfg.printer);device->setCurrentIndex(std::max(0,deviceIndex));
 auto*dpi=combo(f,"Resolution (DPI)",{"150","300","600","1200"},1);dpi->setCurrentText(QString::number(cfg.dpi));auto*copies=new QSpinBox;copies->setRange(1,99);copies->setValue(cfg.copies);f->addRow("Copies (printer)",copies);
 auto*p=group("Paper and orientation");QList<QSizeF> sizes{{210,297},{297,420},{420,594},{594,841},{841,1189},{215.9,279.4},{215.9,355.6}};int si=7;for(int i=0;i<sizes.size();++i)if((sizes[i]==cfg.paper)||(QSizeF(sizes[i].height(),sizes[i].width())==cfg.paper))si=i;
 auto*paper=combo(p,"Paper size",{"ISO A4 (210 × 297 mm)","ISO A3 (297 × 420 mm)","ISO A2 (420 × 594 mm)","ISO A1 (594 × 841 mm)","ISO A0 (841 × 1189 mm)","Letter","Legal","Custom"},si);
 auto*orient=combo(p,"Orientation",{"Landscape","Portrait"},cfg.paper.width()>=cfg.paper.height()?0:1);auto*pw=spin(p,"Width (mm)",cfg.paper.width(),20,5000);auto*ph=spin(p,"Height (mm)",cfg.paper.height(),20,5000);auto*margin=spin(p,"Margins (mm)",cfg.margin,0,100);auto*up=check(p,"Plot upside-down",cfg.upside);
 auto*a=group("Area and placement");auto*area=combo(a,"What to plot",{"Extents","Display","Window","Layout viewport"},cfg.area);auto*pick=new QPushButton("Select window in drawing…");a->addRow(pick);
 auto rect=cfg.window.isValid()?cfg.window:bounds(cv);auto*x1=spin(a,"Window E min",rect.left(),-1e12,1e12,4);auto*y1=spin(a,"Window N min",rect.top(),-1e12,1e12,4);auto*x2=spin(a,"Window E max",rect.right(),-1e12,1e12,4);auto*y2=spin(a,"Window N max",rect.bottom(),-1e12,1e12,4);auto*center=check(a,"Center plot",cfg.center);auto*ox=spin(a,"Offset X / left (mm)",cfg.offsetX,-5000,5000);auto*oy=spin(a,"Offset Y / bottom (mm)",cfg.offsetY,-5000,5000);
 auto*s=group("Physical scale");auto*fit=check(s,"Fit to paper",cfg.fit);auto*scale=combo(s,"Standard scale",{"Custom","1:1","1:10","1:20","1:25","1:50","1:75","1:100","1:125","1:200","1:250","1:500","1:750","1:1000","1:1250","1:2000","1:2500","1:5000","1:10000"},0);scale->setCurrentText("1:"+QString::number(cfg.denominator));auto*den=spin(s,"Scale 1 : N",cfg.denominator,.0001,1e9,4);
 auto*unit=combo(s,"Drawing units",{"Millimeters","Centimeters","Meters","Kilometers","Inches","Feet","Custom (mm per unit)"},6);QList<double> units{1,10,1000,1000000,25.4,304.8};for(int i=0;i<units.size();++i)if(std::abs(cfg.unit-units[i])<1e-9)unit->setCurrentIndex(i);auto*uv=spin(s,"Millimeters per drawing unit",cfg.unit,.000001,1e12,6);
 auto*o=group("Plot appearance");auto*styles=check(o,"Use plot style",cfg.styles);auto*style=combo(o,"Style",{"Drawing colors","Monochrome","Grayscale","Custom layer styles"},cfg.style);auto*penEdit=new QPushButton("Edit / import / export layer styles…");o->addRow(penEdit);PenTable pens=cfg.pens;auto*weights=check(o,"Plot object lineweights",cfg.weights);auto*transparent=check(o,"Plot transparency",cfg.transparency);auto*stamp=check(o,"Plot stamp (file / date)",cfg.stamp);auto*save=check(o,"Keep changes in current layout / model",cfg.save);forms->addStretch();
 auto read=[&]{Config c=cfg;c.paper={pw->value(),ph->value()};c.margin=margin->value();c.printer=device->currentData().toString();c.dpi=dpi->currentText().toInt();c.copies=copies->value();c.area=area->currentIndex();c.window=QRectF(QPointF(x1->value(),y1->value()),QPointF(x2->value(),y2->value())).normalized();c.fit=fit->isChecked();c.denominator=den->value();c.unit=uv->value();c.center=center->isChecked();c.offsetX=ox->value();c.offsetY=oy->value();c.styles=styles->isChecked();c.style=style->currentIndex();c.weights=weights->isChecked();c.transparency=transparent->isChecked();c.stamp=stamp->isChecked();c.upside=up->isChecked();c.save=save->isChecked();c.pens=pens;return c;};
 auto*buttons=new QDialogButtonBox(QDialogButtonBox::Cancel);auto*apply=buttons->addButton("Apply settings",QDialogButtonBox::ApplyRole);auto*go=buttons->addButton("Plot…",QDialogButtonBox::AcceptRole);auto*large=buttons->addButton("Full preview",QDialogButtonBox::ActionRole);root->addWidget(buttons);
 auto refresh=[&]{auto c=read();preview->cfg=c;preview->update();const bool valid=c.paper.width()>2*c.margin&&c.paper.height()>2*c.margin&&(c.area!=2||c.window.isValid());auto m=plan(cv,c);go->setEnabled(valid);apply->setEnabled(valid);large->setEnabled(valid);saveProfile->setEnabled(valid);status->setText(!valid?"Invalid paper margins or window.":QString("%1 × %2 mm | Effective scale 1:%3%4").arg(c.paper.width(),0,'f',2).arg(c.paper.height(),0,'f',2).arg(c.unit/m.scale,0,'f',3).arg(!m.clip.contains(m.target.adjusted(.001,.001,-.001,-.001))?" | Drawing exceeds printable area":""));for(auto*b:{x1,y1,x2,y2})b->setEnabled(c.area==2);pick->setEnabled(c.area==2);ox->setEnabled(!c.center);oy->setEnabled(!c.center);den->setEnabled(!c.fit);scale->setEnabled(!c.fit);uv->setEnabled(unit->currentIndex()==6);style->setEnabled(c.styles);penEdit->setEnabled(c.styles&&c.style==3);copies->setEnabled(!c.printer.isEmpty());pw->setEnabled(paper->currentIndex()==7);ph->setEnabled(paper->currentIndex()==7);};
 auto changePaper=[&]{if(paper->currentIndex()<sizes.size()){auto sz=sizes[paper->currentIndex()];if(orient->currentIndex()==0)sz.transpose();pw->setValue(sz.width());ph->setValue(sz.height());}else if((pw->value()>ph->value())!=(orient->currentIndex()==0)){double w=pw->value();pw->setValue(ph->value());ph->setValue(w);}refresh();};
 QObject::connect(paper,&QComboBox::currentIndexChanged,&d,changePaper);QObject::connect(orient,&QComboBox::currentIndexChanged,&d,changePaper);
 QObject::connect(scale,&QComboBox::currentIndexChanged,&d,[&](int i){if(i>0)den->setValue(scale->currentText().section(':',1).toDouble());refresh();});QObject::connect(den,&QDoubleSpinBox::valueChanged,&d,[&](double v){QSignalBlocker b(scale);int i=scale->findText("1:"+QString::number(v));scale->setCurrentIndex(std::max(0,i));refresh();});
 QObject::connect(unit,&QComboBox::currentIndexChanged,&d,[&](int i){if(i<units.size())uv->setValue(units[i]);refresh();});
 for(auto*b:{device,dpi,area,style})QObject::connect(b,&QComboBox::currentIndexChanged,&d,refresh);
 for(auto*b:{pw,ph,margin,x1,y1,x2,y2,ox,oy,uv})QObject::connect(b,&QDoubleSpinBox::valueChanged,&d,refresh);
 for(auto*b:{fit,center,weights,transparent,styles,up,stamp,save})QObject::connect(b,&QCheckBox::toggled,&d,refresh);
 QObject::connect(copies,&QSpinBox::valueChanged,&d,refresh);
 QObject::connect(pick,&QPushButton::clicked,&d,[&]{QDialog picker(&d);picker.setWindowTitle("Select plot window — drag two corners");picker.resize(850,620);auto*l=new QVBoxLayout(&picker);l->addWidget(new QLabel("Drag a rectangle around the area to plot."));auto*v=new Preview(cv);v->picking=true;v->cfg=read();v->cfg.area=0;v->cfg.paper={800,550};v->cfg.margin=15;v->cfg.fit=true;v->cfg.center=true;v->cfg.upside=false;v->cfg.stamp=false;l->addWidget(v,1);v->chosen=[&](QRectF r){x1->setValue(r.left());y1->setValue(r.top());x2->setValue(r.right());y2->setValue(r.bottom());picker.accept();};picker.exec();refresh();});
 auto persist=[&]{settings.setValue("plot/namedProfilesV1",profiles);settings.sync();if(settings.status()!=QSettings::NoError)QMessageBox::warning(&d,"Plot preset","Could not persist presets.");};
 auto listProfiles=[&](QString name){QSignalBlocker b(profile);profile->clear();profile->addItem("Current settings");profile->addItems(profiles.keys());int idx=profile->findText(name);profile->setCurrentIndex(std::max(0,idx));loadProfile->setEnabled(profile->currentIndex()>0);deleteProfile->setEnabled(profile->currentIndex()>0);};
 QObject::connect(profile,&QComboBox::currentIndexChanged,&d,[&](int i){loadProfile->setEnabled(i>0);deleteProfile->setEnabled(i>0);});
 QObject::connect(saveProfile,&QPushButton::clicked,&d,[&]{bool ok=false;QString name=QInputDialog::getText(&d,"Save page setup","Preset name",QLineEdit::Normal,profile->currentIndex()>0?profile->currentText():QString(),&ok).trimmed();if(!ok||name.isEmpty()||name=="Current settings")return;if(profiles.contains(name)&&QMessageBox::question(&d,"Replace page setup","Replace existing preset "+name+"?")!=QMessageBox::Yes)return;profiles[name]=encodeProfile(read());persist();listProfiles(name);});
 QObject::connect(deleteProfile,&QPushButton::clicked,&d,[&]{if(profile->currentIndex()==0)return;QString name=profile->currentText();if(QMessageBox::question(&d,"Delete page setup","Delete preset "+name+"?")!=QMessageBox::Yes)return;profiles.remove(name);persist();listProfiles({});});
 QObject::connect(loadProfile,&QPushButton::clicked,&d,[&]{if(profile->currentIndex()==0)return;auto c=decodeProfile(profiles.value(profile->currentText()).toMap(),read());{
 QSignalBlocker b1(paper),b2(orient),b3(scale),b4(unit);int i=7;for(int n=0;n<sizes.size();++n)if(sizes[n]==c.paper||QSizeF(sizes[n].height(),sizes[n].width())==c.paper)i=n;paper->setCurrentIndex(i);orient->setCurrentIndex(c.paper.width()>=c.paper.height()?0:1);scale->setCurrentIndex(std::max(0,scale->findText("1:"+QString::number(c.denominator))));int u=6;for(int n=0;n<units.size();++n)if(std::abs(units[n]-c.unit)<1e-9)u=n;unit->setCurrentIndex(u);}
 pw->setValue(c.paper.width());ph->setValue(c.paper.height());margin->setValue(c.margin);device->setCurrentIndex(std::max(0,device->findData(c.printer)));dpi->setCurrentText(QString::number(c.dpi));copies->setValue(c.copies);area->setCurrentIndex(c.area);fit->setChecked(c.fit);den->setValue(c.denominator);uv->setValue(c.unit);center->setChecked(c.center);ox->setValue(c.offsetX);oy->setValue(c.offsetY);styles->setChecked(c.styles);style->setCurrentIndex(c.style);weights->setChecked(c.weights);transparent->setChecked(c.transparency);up->setChecked(c.upside);stamp->setChecked(c.stamp);pens=c.pens;refresh();});
 listProfiles({});
 QObject::connect(penEdit,&QPushButton::clicked,&d,[&]{if(editPens(&d,cv,pens))refresh();});
 QObject::connect(large,&QPushButton::clicked,&d,[&]{QDialog full(&d);full.setWindowTitle("NV-CAD | Full plot preview");auto*l=new QVBoxLayout(&full);auto*v=new Preview(cv);v->cfg=read();v->picking=false;l->addWidget(v,1);auto*close=new QPushButton("Back to setup");l->addWidget(close);QObject::connect(close,&QPushButton::clicked,&full,&QDialog::accept);full.showMaximized();full.exec();});
 QObject::connect(buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);QObject::connect(apply,&QPushButton::clicked,&d,[&]{cfg=read();cfg.save=true;d.accept();});QObject::connect(go,&QPushButton::clicked,&d,[&]{auto c=read();if(print(&d,cv,c)){cfg=c;d.accept();}});refresh();return d.exec()==QDialog::Accepted;
}
inline int test(){Canvas cv;cv.entities={{"LINE",{{750000,7100000},{750100,7100050}}}};Config c;c.fit=false;c.denominator=250;c.area=2;c.window=QRectF(750000,7100000,100,50);auto m=plan(cv,c);if(std::abs(m.target.width()-400)>1e-9||std::abs(m.target.height()-200)>1e-9||std::abs(m.target.x()-97)>1e-9)return 90;c.center=false;c.offsetX=12;c.offsetY=20;m=plan(cv,c);if(std::abs(m.target.left()-22)>1e-9||std::abs(m.target.top()-190)>1e-9)return 91;QTemporaryDir d;if(!pdfFile(d.filePath("plot.pdf"),cv,c))return 92;QFile f(d.filePath("plot.pdf"));if(!f.open(QIODevice::ReadOnly)||!f.read(4).startsWith("%PDF"))return 93;c.style=3;c.pens["roads"]={"#123456",.35,50};auto v=encodeProfile(c);Config base;base.window=QRectF(1,2,3,4);auto copy=decodeProfile(v,base);if(copy.paper!=c.paper||copy.denominator!=250||copy.window!=base.window||copy.pens.value("roads").weight!=.35||copy.pens.value("roads").screening!=50)return 94;if(penColor(Qt::red,copy,copy.pens.value("roads"))!=QColor(137,154,171))return 95;PenTable invalid;if(decodePens(QJsonObject{{"roads",QJsonObject{{"color","not-a-color"},{"weight",.1},{"screening",100}}}},invalid))return 96;return 0;}
}
