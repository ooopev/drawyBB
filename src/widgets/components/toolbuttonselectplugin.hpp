/*
 * SPDX-FileCopyrightText: 2026 Laurent Montel <montel@kde.org>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "pluginform/pluginform.hpp"
#include <QIcon>
#include <QPalette>
#include <QToolButton>

QIcon physicsShapeIcon(const PluginForm::PluginFormInfo &item, int iconSize, const QPalette &palette);

class ToolButtonSelectPlugin : public QToolButton
{
    Q_OBJECT
public:
    explicit ToolButtonSelectPlugin(const QString &pluginName, QWidget *parent = nullptr);
    ~ToolButtonSelectPlugin() override;

Q_SIGNALS:
    void toolActivated(const PluginForm::PluginFormInfo &item);

private:
    void fillMenu();
    QString m_pluginName;
};
