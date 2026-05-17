#include "widgets/JsonViewWidget.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QPlainTextEdit>
#include <QTabWidget>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>

JsonViewWidget::JsonViewWidget(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    statusLabel_ = new QLabel(QStringLiteral("Idle"), this);
    statusLabel_->setObjectName(QStringLiteral("MutedLabel"));
    layout->addWidget(statusLabel_);

    tabs_ = new QTabWidget(this);
    tree_ = new QTreeWidget(tabs_);
    tree_->setColumnCount(2);
    tree_->setHeaderLabels({QStringLiteral("Key"), QStringLiteral("Value")});
    tree_->setAlternatingRowColors(true);
    raw_ = new QPlainTextEdit(tabs_);
    raw_->setReadOnly(true);
    raw_->setLineWrapMode(QPlainTextEdit::NoWrap);

    tabs_->addTab(tree_, QStringLiteral("Tree"));
    tabs_->addTab(raw_, QStringLiteral("Raw"));
    layout->addWidget(tabs_, 1);
}

void JsonViewWidget::setBusy(const QString &message)
{
    statusLabel_->setText(message);
}

void JsonViewWidget::setError(const QString &message, const QByteArray &body)
{
    statusLabel_->setText(message);
    tree_->clear();
    auto *item = new QTreeWidgetItem(tree_);
    item->setText(0, QStringLiteral("error"));
    item->setText(1, message);
    raw_->setPlainText(QString::fromUtf8(body));
}

void JsonViewWidget::setJson(const QJsonDocument &document, const QByteArray &rawBody)
{
    document_ = document;
    tree_->clear();
    if (document.isNull()) {
        statusLabel_->setText(QStringLiteral("Response was not JSON."));
        raw_->setPlainText(QString::fromUtf8(rawBody));
        return;
    }

    statusLabel_->setText(QStringLiteral("JSON response loaded."));
    if (document.isObject()) {
        const QJsonObject object = document.object();
        for (auto it = object.begin(); it != object.end(); ++it) {
            auto *item = new QTreeWidgetItem(tree_);
            item->setText(0, it.key());
            populateTree(it.value(), item);
        }
    } else if (document.isArray()) {
        const QJsonArray array = document.array();
        for (int i = 0; i < array.size(); ++i) {
            auto *item = new QTreeWidgetItem(tree_);
            item->setText(0, QStringLiteral("[%1]").arg(i));
            populateTree(array.at(i), item);
        }
    }
    tree_->expandToDepth(1);
    raw_->setPlainText(QString::fromUtf8(document.toJson(QJsonDocument::Indented)));
}

void JsonViewWidget::populateTree(const QJsonValue &value, QTreeWidgetItem *parent)
{
    if (value.isObject()) {
        const QJsonObject object = value.toObject();
        parent->setText(1, QStringLiteral("{%1}").arg(object.size()));
        for (auto it = object.begin(); it != object.end(); ++it) {
            auto *child = new QTreeWidgetItem(parent);
            child->setText(0, it.key());
            populateTree(it.value(), child);
        }
        return;
    }
    if (value.isArray()) {
        const QJsonArray array = value.toArray();
        parent->setText(1, QStringLiteral("[%1]").arg(array.size()));
        for (int i = 0; i < array.size(); ++i) {
            auto *child = new QTreeWidgetItem(parent);
            child->setText(0, QStringLiteral("[%1]").arg(i));
            populateTree(array.at(i), child);
        }
        return;
    }
    parent->setText(1, scalarText(value));
}

QString JsonViewWidget::scalarText(const QJsonValue &value) const
{
    if (value.isString())
        return value.toString();
    if (value.isDouble())
        return QString::number(value.toDouble(), 'g', 12);
    if (value.isBool())
        return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    if (value.isNull())
        return QStringLiteral("null");
    if (value.isUndefined())
        return QStringLiteral("undefined");
    return QString();
}

