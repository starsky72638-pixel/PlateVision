#include "Pipeline.h"
#include <QtWidgets>
#include <QtConcurrent/QtConcurrentRun>

namespace {
QPixmap imageOf(const Mat& m) {
    if (m.empty()) return {};
    auto format = m.channels()==1 ? QImage::Format_Grayscale8 : QImage::Format_BGR888;
    return QPixmap::fromImage(QImage(m.data,m.cols,m.rows,m.step,format).copy());
}

class Canvas : public QLabel {
    QPixmap source;
    void fit() {
        if (!source.isNull()) setPixmap(source.scaled(size()-QSize(12,12),
            Qt::KeepAspectRatio,Qt::SmoothTransformation));
    }
    void resizeEvent(QResizeEvent* e) override {
        QLabel::resizeEvent(e);
        fit();
    }
public:
    Canvas() {
        setAlignment(Qt::AlignCenter);
        setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored);
        setMinimumSize(120,68);
        setObjectName("canvas");
    }
    void showImage(const Mat& m, QString empty = "该步骤没有可用结果") {
        source=imageOf(m);
        clear();
        if (source.isNull()) setText(empty);
        else fit();
    }
};

QLabel* label(QString s, const char* style="muted") {
    auto l=new QLabel(s);
    l->setTextFormat(Qt::PlainText);
    l->setObjectName(style);
    return l;
}

class Window : public QWidget {
    Canvas *mainImage=new Canvas, *plate=new Canvas;
    QLabel *name=label("等待导入","title"), *number=label("—","number");
    QLabel *status=label("尚未识别"), *timeLabel=label("—"), *caption=label("");
    QLabel *chars[8], *scores[8], *thumb[8];
    QButtonGroup stages;
    QListWidget* files=new QListWidget;
    QComboBox* method=new QComboBox;
    QPushButton *open=new QPushButton("＋   导入图片"), *copy=new QPushButton("复制号码");
    QFutureWatcher<Recognition> watcher;
    QElapsedTimer timer;
    Recognition result;
    std::shared_ptr<Pipeline> engine=std::make_shared<Pipeline>();
    bool exporting=false;
    QString exportPath;
    void busy(bool b) {
        for (QWidget* w : QList<QWidget*>{files,method,open}) w->setEnabled(!b);
        setAcceptDrops(!b);
        if (b) {
            status->setText("正在处理…");
            copy->setEnabled(false);
        }
    }
    void process() {
        if (!files->currentItem() || watcher.isRunning()) return;
        auto path=files->currentItem()->data(Qt::UserRole).toString();
        name->setText(QFontMetrics(name->font()).elidedText(QFileInfo(path).fileName(),Qt::ElideMiddle,385));
        busy(true);
        timer.restart();
        watcher.setFuture(QtConcurrent::run([core=engine,file=path.toStdWString(),fixed=method->currentIndex()==1]() {
            try { return core->run(file,fixed); }
            catch (const std::exception&) { Recognition r; r.status="error"; return r; }
        }));
    }
    void add(QStringList paths) {
        if (paths.isEmpty() || watcher.isRunning()) return;
        int first=files->count();
        QSignalBlocker block(files);
        for (auto p:paths) {
            auto item=new QListWidgetItem(QFileInfo(p).fileName(),files);
            item->setData(Qt::UserRole,p);
            item->setToolTip(p);
        }
        files->setCurrentRow(first);
        process();
    }
    void dragEnterEvent(QDragEnterEvent* e) override {
        if (e->mimeData()->hasUrls()) e->acceptProposedAction();
    }
    void dropEvent(QDropEvent* e) override {
        QStringList images;
        for (auto url:e->mimeData()->urls()) {
            QString p=url.toLocalFile();
            if (QFileInfo(p).isFile()) images << p;
        }
        add(images);
    }
    void stage(int i) {
        const Mat* options[]={&result.original,&result.display,&result.corrected,&result.cropped,&result.binary};
        const QStringList hints={"原始照片","绿色框为最高分候选区域","旋转矩形校正","校正后裁去周围冗余区域","白色为前景笔画","垂直投影高度表示该列前景像素数量"};
        caption->setText(hints.at(i));
        if (result.original.empty()) {
            mainImage->showImage({},files->count()?"无法读取图片":"拖入车辆照片，或点击左侧「导入图片」");
            return;
        }
        if(i<5) {mainImage->showImage(*options[i]);return;}
        auto& bw=result.binary;
        if (bw.empty()) {mainImage->showImage({});return;}
        Mat chart=Mat::zeros(bw.rows*2,bw.cols,CV_8UC3);
        Mat top;
        cvtColor(bw,top,COLOR_GRAY2BGR);
        top.copyTo(chart.rowRange(0,bw.rows));
        for (int x=0;x<bw.cols;++x) {
            int n=countNonZero(bw.col(x));
            if(n) line(chart,Point(x,chart.rows-1),Point(x,chart.rows-n),Scalar(171,217,82));
        }
        mainImage->showImage(chart);
    }
    void finish() {
        result=watcher.result();
        busy(false);
        QString text;
        for(const auto& part:result.results) text+=QString::fromStdWString(part);
        number->setText(text.isEmpty()?"—":text);
        copy->setEnabled(result.status=="ok");
        const QMap<QString,QString> names={{"ok","匹配完成 · 请核对原图"},{"unknown","存在无法识别的字符"},
           {"detect","未找到车牌区域"},{"correct","校正失败"},{"segment","分割失败"},{"templates","模板不完整"},
           {"read","图片读取失败"},{"recognize","字符匹配失败"}};
        status->setText(names.value(QString::fromStdString(result.status),"处理异常 · "+QString::fromStdString(result.status)));
        timeLabel->setText(QString::number(timer.elapsed())+" ms");
        plate->showImage(result.cropped,"暂无车牌区域");
        for(int i=0;i<8;++i) {
            bool has=i<int(result.characters.size());
            thumb[i]->clear();
            if(has) thumb[i]->setPixmap(imageOf(result.characters[i]).scaled(36,56,Qt::KeepAspectRatio,Qt::FastTransformation));
            chars[i]->setText(i<text.size()?QString(text[i]):"·");
            scores[i]->setText(i<int(result.scores.size())?QString::number(qRound(result.scores[i]*100)):"—");
        }
        stage(stages.checkedId());
        if (exporting) QTimer::singleShot(100,this,[this]{
            bool ok=grab().save(exportPath) && result.status=="ok" && result.results.size()==8;
            QCoreApplication::exit(ok?0:1);
        });
    }
public:
    Window() {
        setWindowTitle("PlateVision   /   车牌识别工作台");
        resize(1200,780);
        setMinimumSize(930,640);
        setAcceptDrops(true);
        setStyleSheet(R"(
        QWidget {background:#f0f4f8;color:#182d44;font:14px "Microsoft YaHei UI"}
        QFrame#side {background:#11263d;border-radius:16px}
        QFrame#side QLabel {background:transparent;color:#b9ccdf}
        QFrame#side QLabel#brand {font:bold 24px "Segoe UI";color:#63e7cb}
        QLabel#title {font:bold 19px "Microsoft YaHei UI"}
        QLabel#muted {color:#516a80}
        QLabel#canvas {background:#102034;color:#b9ccdf;border-radius:12px}
        QLabel#number {font:bold 29px "Microsoft YaHei UI";color:#006d61}
        QLabel#glyph {font:bold 18px "Microsoft YaHei UI";background:white;border-radius:5px;padding:3px}
        QPushButton,QComboBox {background:white;border:1px solid #d6e1eb;border-radius:8px;padding:9px}
        QPushButton:hover {border-color:#028977}
        QPushButton:checked {background:#124459;color:white;border-color:#124459}
        QPushButton#add {background:#62e5c6;color:#092937;font-weight:bold;border:0;padding:12px}
        QPushButton:disabled {color:#8595a6}
        QListWidget {background:transparent;color:#deebfa;border:none;outline:none}
        QListWidget::item {padding:11px 4px;border-radius:6px}
        QListWidget::item:selected {background:#26526a;color:white}
        )");
        auto root=new QHBoxLayout(this);
        root->setContentsMargins(18,18,18,18); root->setSpacing(20);
        auto side=new QFrame; side->setObjectName("side"); side->setFixedWidth(220);
        auto nav=new QVBoxLayout(side); nav->setContentsMargins(16,22,16,18);nav->setSpacing(14);
        nav->addWidget(label("PlateVision","brand"));nav->addWidget(label("车牌识别  /  本地工作台"));
        nav->addSpacing(12);open->setObjectName("add");nav->addWidget(open);
        nav->addWidget(label("分割方案"));
        method->addItems({"自适应 · 七位 / 八位","固定七位 · 对照"});
        nav->addWidget(method);nav->addWidget(label("图片列表"));
        files->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        files->setTextElideMode(Qt::ElideMiddle);
        nav->addWidget(files,1);
        nav->addWidget(label("OpenCV    ×    Qt 6"));
        root->addWidget(side);
        auto work=new QVBoxLayout;root->addLayout(work,1);work->setSpacing(10);
        auto head=new QHBoxLayout;head->addWidget(name,1);head->addWidget(timeLabel);work->addLayout(head);
        auto buttons=new QHBoxLayout;
        int id=0;
        for(auto text:{"原图","定位","校正","裁边","二值化","投影"}) {
            auto b=new QPushButton(text);b->setCheckable(true);stages.addButton(b,id++);buttons->addWidget(b);
        }
        stages.button(1)->setChecked(true);
        work->addLayout(buttons);work->addWidget(mainImage,5);work->addWidget(caption);
        auto row=new QHBoxLayout;
        row->addWidget(plate,3);
        auto detail=new QVBoxLayout;detail->addWidget(number);detail->addWidget(status);row->addLayout(detail,2);
        row->addWidget(copy);work->addLayout(row,1);
        work->addWidget(label("字符切片与匹配分数    /    分数仅用于相似度比较"));
        auto grid=new QGridLayout;
        for(int i=0;i<8;++i) {
            thumb[i]=label("","canvas");thumb[i]->setFixedHeight(62);
            chars[i]=label("·","glyph");scores[i]=label("—");
            int j=0;
            for(auto w:{thumb[i],chars[i],scores[i]}) {
                w->setAlignment(Qt::AlignCenter);grid->addWidget(w,j++,i);
            }
            grid->setColumnStretch(i,1);
        }
        work->addLayout(grid);stage(1);plate->showImage({},"暂无车牌区域");copy->setEnabled(false);
        connect(open,&QPushButton::clicked,this,[this]{add(QFileDialog::getOpenFileNames(this,"选择车辆图片",{},"图片 (*.png *.jpg *.jpeg *.bmp *.tif *.tiff)"));});
        connect(&watcher,&QFutureWatcher<Recognition>::finished,this,[this]{finish();});
        connect(files,&QListWidget::currentRowChanged,this,[this]{process();});
        connect(method,&QComboBox::currentIndexChanged,this,[this]{process();});
        connect(&stages,&QButtonGroup::idClicked,this,[this](int i){stage(i);});
        connect(copy,&QPushButton::clicked,this,[this]{QApplication::clipboard()->setText(number->text());});
    }
    void preview(QString path, QString out) {
        exporting=true;exportPath=out;add({path});
    }
};
}

int workbench(int argc,wchar_t** argv) {
    int count=1;
    char title[]="PlateVision"; char* args[]={title,nullptr};
    QApplication app(count,args);
    Window window;
    if(argc==4) window.setAttribute(Qt::WA_DontShowOnScreen);
    window.show();
    if(argc==4 && wstring(argv[1])==L"--preview")
        window.preview(QString::fromWCharArray(argv[2]),QString::fromWCharArray(argv[3]));
    return app.exec();
}

