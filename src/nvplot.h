#pragma once
// Included after Canvas is defined.
namespace nvplot {
struct Config {
 QSizeF paper{594,420}; double margin=10, denominator=250, unit=1000, offsetX=0,offsetY=0;
 bool fit=true,center=true,weights=true,transparency=false,styles=true,upside=false,stamp=false,save=true;
 int area=0,style=0,dpi=300,copies=1; QString printer; QRectF window,viewport{0,0,1,1};
};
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
 if(c.styles&&c.style==1)color=Qt::black;else if(c.styles&&c.style==2){int gray=qGray(color.rgb());color=QColor(gray,gray,gray);}
 color.setAlphaF(c.transparency?1-std::clamp(e.ownTransparency<0?layer.transparency:e.ownTransparency,0,90)/100.:1);
 QString lt=e.ownLinetype.isEmpty()?layer.linetype:e.ownLinetype;
 Qt::PenStyle ps=lt=="Dashed"?Qt::DashLine:lt=="Dotted"?Qt::DotLine:lt=="Center"?Qt::DashDotLine:Qt::SolidLine;
 double w=c.weights?std::max(.01,e.ownWeight<0?(layer.weight>0?layer.weight:.15):e.ownWeight):.1;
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
 auto*o=group("Plot appearance");auto*styles=check(o,"Use plot style",cfg.styles);auto*style=combo(o,"Style",{"Drawing colors","Monochrome","Grayscale"},cfg.style);auto*weights=check(o,"Plot object lineweights",cfg.weights);auto*transparent=check(o,"Plot transparency",cfg.transparency);auto*stamp=check(o,"Plot stamp (file / date)",cfg.stamp);auto*save=check(o,"Keep changes in current layout / model",cfg.save);forms->addStretch();
 auto read=[&]{Config c=cfg;c.paper={pw->value(),ph->value()};c.margin=margin->value();c.printer=device->currentData().toString();c.dpi=dpi->currentText().toInt();c.copies=copies->value();c.area=area->currentIndex();c.window=QRectF(QPointF(x1->value(),y1->value()),QPointF(x2->value(),y2->value())).normalized();c.fit=fit->isChecked();c.denominator=den->value();c.unit=uv->value();c.center=center->isChecked();c.offsetX=ox->value();c.offsetY=oy->value();c.styles=styles->isChecked();c.style=style->currentIndex();c.weights=weights->isChecked();c.transparency=transparent->isChecked();c.stamp=stamp->isChecked();c.upside=up->isChecked();c.save=save->isChecked();return c;};
 auto*buttons=new QDialogButtonBox(QDialogButtonBox::Cancel);auto*apply=buttons->addButton("Apply settings",QDialogButtonBox::ApplyRole);auto*go=buttons->addButton("Plot…",QDialogButtonBox::AcceptRole);root->addWidget(buttons);
 auto refresh=[&]{auto c=read();preview->cfg=c;preview->update();const bool valid=c.paper.width()>2*c.margin&&c.paper.height()>2*c.margin&&(c.area!=2||c.window.isValid());auto m=plan(cv,c);go->setEnabled(valid);apply->setEnabled(valid);status->setText(!valid?"Invalid paper margins or window.":QString("%1 × %2 mm | Effective scale 1:%3%4").arg(c.paper.width(),0,'f',2).arg(c.paper.height(),0,'f',2).arg(c.unit/m.scale,0,'f',3).arg(!m.clip.contains(m.target.adjusted(.001,.001,-.001,-.001))?" | Drawing exceeds printable area":""));for(auto*b:{x1,y1,x2,y2})b->setEnabled(c.area==2);pick->setEnabled(c.area==2);ox->setEnabled(!c.center);oy->setEnabled(!c.center);den->setEnabled(!c.fit);scale->setEnabled(!c.fit);uv->setEnabled(unit->currentIndex()==6);style->setEnabled(c.styles);copies->setEnabled(!c.printer.isEmpty());pw->setEnabled(paper->currentIndex()==7);ph->setEnabled(paper->currentIndex()==7);};
 auto changePaper=[&]{if(paper->currentIndex()<sizes.size()){auto sz=sizes[paper->currentIndex()];if(orient->currentIndex()==0)sz.transpose();pw->setValue(sz.width());ph->setValue(sz.height());}else if((pw->value()>ph->value())!=(orient->currentIndex()==0)){double w=pw->value();pw->setValue(ph->value());ph->setValue(w);}refresh();};
 QObject::connect(paper,&QComboBox::currentIndexChanged,&d,changePaper);QObject::connect(orient,&QComboBox::currentIndexChanged,&d,changePaper);
 QObject::connect(scale,&QComboBox::currentIndexChanged,&d,[&](int i){if(i>0)den->setValue(scale->currentText().section(':',1).toDouble());refresh();});QObject::connect(den,&QDoubleSpinBox::valueChanged,&d,[&](double v){QSignalBlocker b(scale);int i=scale->findText("1:"+QString::number(v));scale->setCurrentIndex(std::max(0,i));refresh();});
 QObject::connect(unit,&QComboBox::currentIndexChanged,&d,[&](int i){if(i<units.size())uv->setValue(units[i]);refresh();});
 for(auto*b:{device,dpi,area,style})QObject::connect(b,&QComboBox::currentIndexChanged,&d,refresh);
 for(auto*b:{pw,ph,margin,x1,y1,x2,y2,ox,oy,uv})QObject::connect(b,&QDoubleSpinBox::valueChanged,&d,refresh);
 for(auto*b:{fit,center,weights,transparent,styles,up,stamp,save})QObject::connect(b,&QCheckBox::toggled,&d,refresh);
 QObject::connect(copies,&QSpinBox::valueChanged,&d,refresh);
 QObject::connect(pick,&QPushButton::clicked,&d,[&]{QDialog picker(&d);picker.setWindowTitle("Select plot window — drag two corners");picker.resize(850,620);auto*l=new QVBoxLayout(&picker);l->addWidget(new QLabel("Drag a rectangle around the area to plot."));auto*v=new Preview(cv);v->picking=true;v->cfg=read();v->cfg.area=0;v->cfg.paper={800,550};v->cfg.margin=15;v->cfg.fit=true;v->cfg.center=true;v->cfg.upside=false;v->cfg.stamp=false;l->addWidget(v,1);v->chosen=[&](QRectF r){x1->setValue(r.left());y1->setValue(r.top());x2->setValue(r.right());y2->setValue(r.bottom());picker.accept();};picker.exec();refresh();});
 QObject::connect(buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);QObject::connect(apply,&QPushButton::clicked,&d,[&]{cfg=read();cfg.save=true;d.accept();});QObject::connect(go,&QPushButton::clicked,&d,[&]{auto c=read();if(print(&d,cv,c)){cfg=c;d.accept();}});refresh();return d.exec()==QDialog::Accepted;
}
inline int test(){Canvas cv;cv.entities={{"LINE",{{750000,7100000},{750100,7100050}}}};Config c;c.fit=false;c.denominator=250;c.area=2;c.window=QRectF(750000,7100000,100,50);auto m=plan(cv,c);if(std::abs(m.target.width()-400)>1e-9||std::abs(m.target.height()-200)>1e-9||std::abs(m.target.x()-97)>1e-9)return 90;c.center=false;c.offsetX=12;c.offsetY=20;m=plan(cv,c);if(std::abs(m.target.left()-22)>1e-9||std::abs(m.target.top()-190)>1e-9)return 91;QTemporaryDir d;if(!pdfFile(d.filePath("plot.pdf"),cv,c))return 92;QFile f(d.filePath("plot.pdf"));if(!f.open(QIODevice::ReadOnly)||!f.read(4).startsWith("%PDF"))return 93;return 0;}
}
