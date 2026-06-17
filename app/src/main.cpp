#include <QGuiApplication>
#include <QQmlApplicationEngine>

int main(int argc, char *argv[])
{
    // QGuiApplication：纯 QML 应用只需 QtGui 级事件循环，无需引入 QtWidgets 依赖
    // argc/argv 传入命令行参数供 Qt 内部解析
    QGuiApplication app(argc, argv);

    // 设置应用元信息，影响任务栏显示名、QSettings 默认路径等
    app.setApplicationName("ShellCLI");
    app.setApplicationVersion("0.1.0");

    // 构造 QML 引擎——管理 QML 组件加载、场景图渲染
    QQmlApplicationEngine engine;
    
    // 构造 QML 入口 URL。qrc:/ShellCLI/ 前缀来自 qt_add_qml_module 自动生成的资源系统。
    // QStringLiteral 保证字符串在编译期就进入只读数据段，零运行时开销
    const QUrl url(QStringLiteral("qrc:/qt/qml/ShellCLI/qml/main.qml"));
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
        &app, []() {QCoreApplication::exit(-1);},
        
        // 注册错误处理——QML 加载失败时调用 QCoreApplication::exit(-1) 退出。
        // Qt::QueuedConnection 很重要：objectCreationFailed 可能在引擎内部同栈帧触发，
        // 此时直接 exit() 会导致栈回退异常，用队列连接确保当前事件循环清空后再退出
        Qt::QueuedConnection);
    
        // 加载 QML 入口文件
    engine.load(url);

    // 进入 Qt 事件循环——exec() 阻塞直到窗口关闭
    return app.exec();
}