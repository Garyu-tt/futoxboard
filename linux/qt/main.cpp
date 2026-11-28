// FutoXBoard non-commercial Linux port. See LICENSE.md.
// Research harness, not a system keyboard. No user text persistence or capture.
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTextBoundaryFinder>
#include <QVariant>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <memory>
#include "../engine.h"

class ProbeEngine final : public QObject {
    Q_OBJECT
    std::unique_ptr<fxb_engine, decltype(&fxb_destroy)> engine{fxb_create("uk"), fxb_destroy};
    bool ready = false;
public:
    ProbeEngine() {
        if (!engine) return;
        ready = true;
        for (const auto &word : {QStringLiteral("hello"), QStringLiteral("привет"), QStringLiteral("привіт")}) {
            const auto utf8 = word.toUtf8();
            if (fxb_add(engine.get(),utf8.constData(),utf8.size(),100) != FXB_OK)
                ready = false;
        }
    }
    bool initialized() const { return ready; }
    Q_INVOKABLE int lookup(const QString &word, bool active, bool sensitive) const {
        if (!active || sensitive || !ready) return -1;
        const auto utf8 = word.toUtf8();
        int score = -1;
        return fxb_lookup(engine.get(),utf8.constData(),utf8.size(),&score)==FXB_OK ? score : -1;
    }
    Q_INVOKABLE int previousBoundary(const QString &text, int cursor) const {
        if (cursor<=0 || cursor>text.size()) return 0;
        QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme,text);
        finder.setPosition(cursor);
        return qMax(0,finder.toPreviousBoundary());
    }
};

int main(int argc,char **argv) {
    QGuiApplication app(argc,argv);
    ProbeEngine backend;
    if (!backend.initialized()) return 2;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("probeEngine",&backend);
    const auto args = app.arguments();
    const int preview = args.indexOf(QStringLiteral("--layout-preview"));
    const bool layoutMode = preview >= 0;
    if (layoutMode) {
        if (preview + 1 >= args.size()) return 5;
        QFile file(args.at(preview + 1));
        if (!file.open(QIODevice::ReadOnly) || file.size() > 4*1024*1024) return 5;
        QJsonParseError error;
        const auto doc = QJsonDocument::fromJson(file.readAll(), &error);
        if (error.error != QJsonParseError::NoError || !doc.isObject()) return 5;
        const auto obj = doc.object();
        for (const auto &lang : {"en_US","ru","uk","lt"})
            if (!obj.value(QString::fromLatin1(lang)).isObject()) return 5;
        engine.rootContext()->setContextProperty("previewLayouts",obj.toVariantMap());
    }
    engine.load(QUrl(layoutMode ? QStringLiteral("qrc:/LayoutPreview.qml") : QStringLiteral("qrc:/Probe.qml")));
    if (engine.rootObjects().isEmpty()) return 3;
    if (app.arguments().contains(QStringLiteral("--self-test"))) {
        QVariant result;
        if (!QMetaObject::invokeMethod(engine.rootObjects().first(),"runProbe",
                                       Q_RETURN_ARG(QVariant,result)) || !result.toBool())
            return 4;
        qInfo("%s", layoutMode ? "Qt original layout preview PASS" : "Qt input session smoke PASS");
        return 0;
    }
    return app.exec();
}
#include "main.moc"
