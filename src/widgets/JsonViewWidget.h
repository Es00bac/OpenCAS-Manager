#pragma once

#include <QJsonDocument>
#include <QWidget>

class QLabel;
class QPlainTextEdit;
class QTabWidget;
class QTreeWidget;
class QTreeWidgetItem;

class JsonViewWidget : public QWidget {
    Q_OBJECT
public:
    explicit JsonViewWidget(QWidget *parent = nullptr);

    void setBusy(const QString &message);
    void setError(const QString &message, const QByteArray &body = QByteArray());
    void setJson(const QJsonDocument &document, const QByteArray &rawBody);
    QJsonDocument json() const { return document_; }

private:
    void populateTree(const QJsonValue &value, QTreeWidgetItem *parent);
    QString scalarText(const QJsonValue &value) const;

    QJsonDocument document_;
    QLabel *statusLabel_ = nullptr;
    QTreeWidget *tree_ = nullptr;
    QPlainTextEdit *raw_ = nullptr;
    QTabWidget *tabs_ = nullptr;
};

