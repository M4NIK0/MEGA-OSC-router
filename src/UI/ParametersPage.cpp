/*
** NYANIKO PROJECT, 2026
** ParametersPage.cpp
** File description:
** MEGA-OSC-router
*/

#include "ParametersPage.hpp"

#include "../VRChat/AvatarConfig.hpp"

#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QSettings>
#include <QSortFilterProxyModel>
#include <QTimer>
#include <QTreeView>
#include <QVBoxLayout>

#include <chrono>

namespace
{
    enum Column { NameColumn, TypeColumn, AccessColumn, ValueColumn,
                  ColumnCount };

    constexpr const char *AvatarSetting = "lastAvatarId";
    constexpr auto RefreshInterval = std::chrono::milliseconds(100);
    constexpr qint64 LoadRetryInterval = 1000; // ms
}

ParametersPage::ParametersPage(Router &router)
    : _monitor(router), _model(0, ColumnCount), _avatarLabel(new QLabel)
{
    this->_model.setHorizontalHeaderLabels(
        {"Parameter", "Type", "Access", "Value"});

    auto *filtered = new QSortFilterProxyModel(this);
    filtered->setSourceModel(&this->_model);
    filtered->setFilterKeyColumn(NameColumn);
    filtered->setFilterCaseSensitivity(Qt::CaseInsensitive);
    filtered->setSortCaseSensitivity(Qt::CaseInsensitive);

    auto *view = new QTreeView;
    view->setModel(filtered);
    view->setRootIsDecorated(false);
    view->setUniformRowHeights(true);
    view->setAlternatingRowColors(true);
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->setSortingEnabled(true);
    view->sortByColumn(NameColumn, Qt::AscendingOrder);
    view->header()->setStretchLastSection(true);
    view->setColumnWidth(NameColumn, 320);
    view->setColumnWidth(AccessColumn, 130);

    auto *filter = new QLineEdit;
    filter->setPlaceholderText("Filter parameters");
    filter->setClearButtonEnabled(true);
    connect(filter, &QLineEdit::textChanged, filtered,
            &QSortFilterProxyModel::setFilterFixedString);

    // Avatar names come from the network: do not interpret them as HTML.
    this->_avatarLabel->setTextFormat(Qt::PlainText);
    this->_avatarLabel->setWordWrap(true);
    this->_avatarLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(this->_avatarLabel);
    layout->addWidget(filter);
    layout->addWidget(view);

    // VRChat only announces the avatar when it changes, so assume that the
    // last one is still in use.
    this->setAvatar(QSettings().value(AvatarSetting).toString());

    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this]() { this->refresh(); });
    timer->start(RefreshInterval);
}

void ParametersPage::refresh()
{
    const VRChatMonitor::Updates updates = this->_monitor.takeUpdates();
    if (updates.avatarId) {
        this->_avatarConfirmed = true;
        this->setAvatar(QString::fromStdString(*updates.avatarId));
        QSettings().setValue(AvatarSetting, this->_avatarId);
    }
    // VRChat may write the list only some time after the avatar change.
    if (!this->_configLoaded && !this->_avatarId.isEmpty() &&
        this->_lastLoadAttempt.hasExpired(LoadRetryInterval))
        this->loadParameters();
    for (const auto &[name, value] : updates.parameters)
        this->setValue(QString::fromStdString(name), value);
}

void ParametersPage::setAvatar(const QString &avatarId)
{
    this->_avatarId = avatarId;
    this->_configLoaded = false;
    this->_rows.clear();
    this->_model.removeRows(0, this->_model.rowCount());
    this->updateLabel();
    if (!avatarId.isEmpty())
        this->loadParameters();
}

void ParametersPage::loadParameters()
{
    this->_lastLoadAttempt.start();
    const auto config = loadAvatarConfig(this->_avatarId);
    if (!config)
        return;

    this->_configLoaded = true;
    for (const auto &parameter : config->parameters) {
        const int row = this->rowOf(parameter.name);
        this->_model.item(row, TypeColumn)->setText(parameter.type);
        this->_model.item(row, AccessColumn)
            ->setText(parameter.readable && parameter.writable ? "Read / write"
                      : parameter.writable                     ? "Write"
                                                               : "Read");
    }
    this->updateLabel(config->name);
}

void ParametersPage::updateLabel(const QString &avatarName)
{
    if (this->_avatarId.isEmpty()) {
        this->_avatarLabel->setText(
            "Waiting for VRChat. Enable OSC in its action menu, then change "
            "avatar to list all parameters.");
        return;
    }

    QString text = this->_avatarConfirmed ? "Avatar: " : "Last known avatar: ";
    text += avatarName.isEmpty() ? this->_avatarId
                                 : avatarName + " (" + this->_avatarId + ")";
    if (!this->_configLoaded)
        text += "\nVRChat's parameter list was not found: showing only the "
                "parameters received so far.";
    else if (!this->_avatarConfirmed)
        text += "\nChange avatar in VRChat if this is not the current one.";
    this->_avatarLabel->setText(text);
}

int ParametersPage::rowOf(const QString &name)
{
    const auto existing = this->_rows.constFind(name);
    if (existing != this->_rows.constEnd())
        return *existing;

    QList<QStandardItem *> items;
    for (int column = 0; column < ColumnCount; ++column)
        items.append(new QStandardItem);
    items[NameColumn]->setText(name);
    items[NameColumn]->setToolTip("/avatar/parameters/" + name);
    const int row = this->_model.rowCount();
    this->_model.appendRow(items);
    this->_rows.insert(name, row);
    return row;
}

void ParametersPage::setValue(const QString &name, const ParameterValue &value)
{
    QString type;
    QString text;
    if (const auto *boolean = std::get_if<bool>(&value)) {
        type = "Bool";
        text = *boolean ? "true" : "false";
    } else if (const auto *integer = std::get_if<std::int32_t>(&value)) {
        type = "Int";
        text = QString::number(*integer);
    } else {
        type = "Float";
        text = QString::number(std::get<float>(value), 'f', 3);
    }

    const int row = this->rowOf(name);
    this->_model.item(row, ValueColumn)->setText(text);
    if (this->_model.item(row, TypeColumn)->text().isEmpty()) {
        this->_model.item(row, TypeColumn)->setText(type);
        this->_model.item(row, AccessColumn)->setText("Read");
    }
}
