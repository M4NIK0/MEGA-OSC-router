/*
** NYANIKO PROJECT, 2026
** RoutingPage.cpp
** File description:
** MEGA-OSC-router
*/

#include "RoutingPage.hpp"

#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace
{
    enum Column { NameColumn, HostColumn, PortColumn, ColumnCount };

    constexpr int MaxPort = std::numeric_limits<std::uint16_t>::max();

    void addRow(QTableWidget *table, const QString &name, const QString &host,
                int port)
    {
        const int row = table->rowCount();
        table->insertRow(row);
        table->setItem(row, NameColumn, new QTableWidgetItem(name));
        table->setItem(row, HostColumn, new QTableWidgetItem(host));
        table->setItem(row, PortColumn,
                       new QTableWidgetItem(QString::number(port)));
    }

    QString cellText(const QTableWidget *table, int row, int column)
    {
        const QTableWidgetItem *item = table->item(row, column);
        return item ? item->text().trimmed() : QString();
    }

    std::vector<RouterEndpoint> readEndpoints(const QTableWidget *table)
    {
        std::vector<RouterEndpoint> endpoints;
        for (int row = 0; row < table->rowCount(); ++row) {
            const QString name = cellText(table, row, NameColumn);
            const QString host = cellText(table, row, HostColumn);
            bool valid = false;
            const int port = cellText(table, row, PortColumn).toInt(&valid);
            if (!valid || port < 1 || port > MaxPort)
                throw std::invalid_argument(
                    "The port of '" + name.toStdString() +
                    "' must be a number from 1 to 65535");
            if (host.isEmpty())
                throw std::invalid_argument("'" + name.toStdString() +
                                            "' needs a host");
            endpoints.push_back({name.toStdString(),
                                 static_cast<std::uint16_t>(port),
                                 host.toStdString()});
        }
        return endpoints;
    }

    QSpinBox *createPortEditor(std::uint16_t port)
    {
        auto *editor = new QSpinBox;
        editor->setRange(1, MaxPort);
        editor->setValue(port);
        return editor;
    }
}

RoutingPage::RoutingPage(const RouterConfig &config,
                         std::function<bool(const RouterConfig &)> apply,
                         std::function<void(const QString &)> showError)
    : _vrchatHost(new QLineEdit(QString::fromStdString(config.vrchat.host))),
      _vrchatOutputPort(createPortEditor(config.vrchat.outputPort)),
      _vrchatInputPort(createPortEditor(config.vrchat.inputPort)),
      _applyButton(new QPushButton("Apply and save"))
{
    auto *endpoints = new QHBoxLayout;
    endpoints->addWidget(this->createEndpointEditor(
        "Inlets (received by the router)", "Listen on", "inlet", "127.0.0.1",
        config.inputs, this->_inputs));
    endpoints->addWidget(this->createEndpointEditor(
        "Outlets (sent by the router)", "Target host", "outlet", "127.0.0.1",
        config.outputs, this->_outputs));

    auto *vrchat = new QGroupBox("VRChat");
    auto *form = new QFormLayout(vrchat);
    form->addRow("Host", this->_vrchatHost);
    form->addRow("Send to port", this->_vrchatOutputPort);
    form->addRow("Receive on port", this->_vrchatInputPort);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(endpoints);
    layout->addWidget(vrchat);
    layout->addWidget(this->_applyButton, 0, Qt::AlignRight);
    this->_applyButton->setEnabled(false);

    connect(this->_vrchatHost, &QLineEdit::textChanged, this,
            [this]() { this->markChanged(); });
    for (QSpinBox *editor : {this->_vrchatOutputPort, this->_vrchatInputPort})
        connect(editor, &QSpinBox::valueChanged, this,
                [this]() { this->markChanged(); });
    connect(this->_applyButton, &QPushButton::clicked, this,
            [this, apply = std::move(apply),
             showError = std::move(showError)]() {
                try {
                    if (apply(this->editedConfig()))
                        this->_applyButton->setEnabled(false);
                } catch (const std::exception &error) {
                    showError(error.what());
                }
            });
}

QWidget *RoutingPage::createEndpointEditor(
    const QString &title, const QString &hostLabel, const QString &defaultName,
    const QString &defaultHost, const std::vector<RouterEndpoint> &list,
    QTableWidget *&table)
{
    table = new QTableWidget(0, ColumnCount);
    table->setHorizontalHeaderLabels({"Name", hostLabel, "Port"});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->verticalHeader()->hide();
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(true);
    for (const auto &endpoint : list)
        addRow(table, QString::fromStdString(endpoint.name),
               QString::fromStdString(endpoint.host), endpoint.port);

    auto *addButton = new QPushButton("Add");
    auto *removeButton = new QPushButton("Remove");
    removeButton->setEnabled(false);

    auto *group = new QGroupBox(title);
    auto *layout = new QVBoxLayout(group);
    auto *buttons = new QHBoxLayout;
    buttons->addWidget(addButton);
    buttons->addWidget(removeButton);
    buttons->addStretch();
    layout->addWidget(table);
    layout->addLayout(buttons);

    connect(table, &QTableWidget::itemChanged, this,
            [this]() { this->markChanged(); });
    connect(table, &QTableWidget::itemSelectionChanged, removeButton,
            [table, removeButton]() {
                removeButton->setEnabled(
                    table->selectionModel()->hasSelection());
            });
    connect(addButton, &QPushButton::clicked, this,
            [table, defaultName, defaultHost]() {
                // Suggest the port following the highest one in the list.
                int port = 9001;
                for (int row = 0; row < table->rowCount(); ++row)
                    port = std::max(port,
                                    cellText(table, row, PortColumn).toInt());
                const int row = table->rowCount();
                addRow(table, defaultName + QString::number(row + 1),
                       defaultHost, std::min(port + 1, MaxPort));
                table->setCurrentCell(row, PortColumn);
                table->editItem(table->item(row, PortColumn));
            });
    connect(removeButton, &QPushButton::clicked, this, [this, table]() {
        QList<int> rows;
        for (const auto &index : table->selectionModel()->selectedRows())
            rows.append(index.row());
        std::sort(rows.begin(), rows.end(), std::greater<>());
        for (const int row : rows)
            table->removeRow(row);
        this->markChanged();
    });
    return group;
}

void RoutingPage::markChanged()
{
    this->_applyButton->setEnabled(true);
}

RouterConfig RoutingPage::editedConfig() const
{
    const QString host = this->_vrchatHost->text().trimmed();
    if (host.isEmpty())
        throw std::invalid_argument("VRChat needs a host");
    return {
        readEndpoints(this->_inputs),
        readEndpoints(this->_outputs),
        {
            static_cast<std::uint16_t>(this->_vrchatInputPort->value()),
            static_cast<std::uint16_t>(this->_vrchatOutputPort->value()),
            host.toStdString()
        }
    };
}
