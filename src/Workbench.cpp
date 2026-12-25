#include "Pipeline.h"
#include <QtWidgets>
#include <QtConcurrent/QtConcurrentRun>

namespace {
const QStringList titles={"选择图片","原图和检测框","畸变矫正","裁剪白边","二值化照片","字符分割","显示识别结果"};

QImage pixels(const Mat& m) {
    if(m.empty()) return {};
    auto format=m.channels()==1 ? QImage::Format_Grayscale8 : QImage::Format_BGR888;
    return QImage(m.data,m.cols,m.rows,m.step,format).copy();
}

QImage picture(const Recognition& r,int step) {
    if(step==1) return pixels(r.display);
    if(step==2) return pixels(r.corrected);
    if(step==3) return pixels(r.cropped);
    if(step==4) return pixels(r.binary);
    if(r.characters.empty()) return {};
    QImage strip(int(r.characters.size())*100,144,QImage::Format_RGB32);
    strip.fill(Qt::white);
    QPainter painter(&strip);
    for(int i=0;i<int(r.characters.size());++i) {
        QImage ch=pixels(r.characters[i]).scaled(84,120,Qt::KeepAspectRatio,Qt::FastTransformation);
        painter.fillRect(QRect(i*100+5,6,90,132),QColor("#152337"));
        painter.drawImage(i*100+50-ch.width()/2,72-ch.height()/2,ch);
    }
    return strip;
}

QString number(const Recognition& r) {
    QString s;
    for(const auto& ch:r.results) s+=QString::fromStdWString(ch);
    return s;
}

QString errorText(const Recognition& r) {
    const QMap<QString,QString> errors={{"detect","未定位到车牌，请重新选择图片。"},
        {"read","无法读取图片，请选择有效照片。"},{"correct","车牌矫正失败。"},
        {"segment","无法分割字符。"},{"templates","缺少字符模板。"},{"recognize","无法完成匹配。"}};
    return errors.value(QString::fromStdString(r.status),"该步骤处理失败，请换一张图片。");
}

bool success(const Recognition& r) {
    return r.status=="ok" || r.status=="unknown";
}
Recognition compute(Pipeline& core,const QString& file,int step) {
    try { return core.run(file.toStdWString(),false,step); }
    catch(const std::exception&) {return {};}
}

// Each call stops before later steps. Only the final response has text.
int exportStep(QString file,int step,QString output) {
    if(step<1 || step>6) return 2;
    Pipeline core;
    auto r=compute(core,file,step);
    QJsonObject json;
    json["step"]=step;
    if(success(r)) {
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        if(!picture(r,step).save(&buffer,"PNG")) return 3;
        json["image"]=QString::fromLatin1(png.toBase64());
        if(step==6) {
            json["number"]=number(r);
            QJsonArray scores;
            for(double v:r.scores) scores.append(qRound(v*100));
            json["scores"]=scores;
        }
    } else json["error"]=errorText(r);
    QFile f(output);
    if(!f.open(QIODevice::WriteOnly)) return 4;
    auto data=QJsonDocument(json).toJson(QJsonDocument::Compact);
    return f.write(data)==data.size()?0:4;
}

class Screen : public QLabel {
    QImage source;
    void fit() {
        if(!source.isNull())
            setPixmap(QPixmap::fromImage(source.scaled(size()-QSize(20,20),Qt::KeepAspectRatio,Qt::SmoothTransformation)));
    }
    void resizeEvent(QResizeEvent* e) override {QLabel::resizeEvent(e);fit();}
public:
    Screen(){setAlignment(Qt::AlignCenter);setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored);}
    void display(QImage img) {source=img;clear();fit();}
};

class Window : public QWidget {
    Screen* screen=new Screen;
    QLabel *caption=new QLabel, *result=new QLabel, *info=new QLabel;
    QPushButton *next=new QPushButton("下一步  →");
    QVector<QPushButton*> buttons;
    int current=0;
    QString file;
    QFutureWatcher<Recognition> pending;
    std::shared_ptr<Pipeline> engine=std::make_shared<Pipeline>();
    bool testing=false;
    void state(bool busy) {
        for(int i=0;i<buttons.size();++i) {
            buttons[i]->setEnabled(!busy && (i==0 || (current>0 && i<=current+1)));
            buttons[i]->setChecked(i>0 && i==current);
        }
        next->setEnabled(!busy && current>0 && current<6);
    }
    void choose(QString path) {
        if(path.isEmpty()) return;
        file=path;
        current=0;
        result->clear();info->clear();screen->display({});
        advance(1);
    }
    void advance(int step) {
        if(pending.isRunning() || step<1 || step>6 || step>current+1) return;
        state(true);
        result->clear();info->clear();
        caption->setText("正在处理…");
        pending.setProperty("step",step);
        pending.setFuture(QtConcurrent::run([core=engine,path=file,step]{return compute(*core,path,step);}));
    }
    void finished() {
        auto r=pending.result();
        int step=pending.property("step").toInt();
        if(!success(r)) {
            caption->setText(errorText(r));state(false);
            if(testing) QCoreApplication::exit(2);
            return;
        }
        current=step;
        caption->setText(QString("%1 / 6    %2").arg(step).arg(titles[step]));
        screen->display(picture(r,step));
        if(step==6) {
            result->setText(number(r));
            QStringList values;
            for(double v:r.scores) values<<QString::number(qRound(v*100));
            info->setText("匹配分数    "+values.join("    ")+"    ·    请核对原图");
        }
        state(false);
        if(testing) {
            if(step<6 && (!r.results.empty() || !result->text().isEmpty())) QCoreApplication::exit(3);
            else if(step==6) QCoreApplication::exit(result->text().isEmpty()?4:0);
            else QTimer::singleShot(1,next,&QPushButton::click);
        }
    }
public:
    Window() {
        setWindowTitle("车牌识别系统 · PlateVision");
        resize(1100,700);setMinimumSize(760,560);
        setStyleSheet(R"(
        QWidget { background:white;color:#163361;font:15px "Microsoft YaHei UI" }
        QFrame#side { background:#f4f6fa;border-left:1px solid #d7dfeb }
        QLabel#banner { background:#1e3c78;color:white;font:bold 25px "Microsoft YaHei UI" }
        QLabel#heading {font:bold 18px "Microsoft YaHei UI"}
        QLabel#number {font:bold 32px "Microsoft YaHei UI";color:#12674d}
        QPushButton {background:white;border:1px solid #c8d2e3;border-radius:5px;min-height:38px}
        QPushButton:hover {border-color:#2565ba;background:#e9f1ff}
        QPushButton:checked {background:#deebff;color:#184e98;border-color:#5a86c7}
        QPushButton#next:enabled {background:#1e3c78;color:white}
        QPushButton:disabled {background:#edf0f5;color:#808a9a}
        )");
        auto root=new QVBoxLayout(this);root->setContentsMargins(0,0,0,0);root->setSpacing(0);
        auto title=new QLabel("车  牌  识  别  系  统");title->setObjectName("banner");
        title->setAlignment(Qt::AlignCenter);title->setFixedHeight(60);root->addWidget(title);
        auto row=new QHBoxLayout;root->addLayout(row,1);
        auto view=new QVBoxLayout;view->setContentsMargins(18,25,18,28);
        caption->setObjectName("heading");caption->setText("请选择图片开始识别");
        result->setObjectName("number");
        for(auto l:{caption,result,info}) l->setAlignment(Qt::AlignCenter);
        view->addWidget(caption);view->addWidget(screen,1);view->addWidget(result);view->addWidget(info);
        row->addLayout(view,1);
        auto panel=new QFrame;panel->setObjectName("side");panel->setFixedWidth(214);row->addWidget(panel);
        auto nav=new QVBoxLayout(panel);nav->setContentsMargins(12,18,12,20);nav->setSpacing(7);
        for(int i=0;i<=6;++i) {
            auto b=new QPushButton(titles[i]);b->setCheckable(i!=0);buttons<<b;nav->addWidget(b);
            connect(b,&QPushButton::clicked,this,[this,i]{
                if(i) advance(i);
                else choose(QFileDialog::getOpenFileName(this,"选择图片",QCoreApplication::applicationDirPath()+"/examples",
                         "图片 (*.jpg *.jpeg *.png *.bmp *.tif *.tiff)"));
            });
        }
        nav->addSpacing(12);next->setObjectName("next");nav->addWidget(next);
        auto quit=new QPushButton("退出程序");nav->addWidget(quit);nav->addStretch();
        connect(next,&QPushButton::clicked,this,[this]{advance(current+1);});
        connect(quit,&QPushButton::clicked,this,&QWidget::close);
        connect(&pending,&QFutureWatcher<Recognition>::finished,this,[this]{finished();});
        state(false);
    }
    void test(QString path){ testing=true;choose(path); }
};
}

int workbench(int argc,wchar_t** argv) {
    if(argc==5 && wstring(argv[1])==L"--step")
        return exportStep(QString::fromWCharArray(argv[2]),QString::fromWCharArray(argv[3]).toInt(),QString::fromWCharArray(argv[4]));
    int count=1;char title[]="PlateVision";char* args[]={title,nullptr};
    QApplication app(count,args);
    Window window;
    if(argc==3 && wstring(argv[1])==L"--test-flow") {
        window.setAttribute(Qt::WA_DontShowOnScreen);
        window.test(QString::fromWCharArray(argv[2]));
    }
    window.show();
    return app.exec();
}

