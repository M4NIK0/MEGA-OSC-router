/*
** NYANIKO PROJECT, 2026
** Theme.cpp
** File description:
** MEGA-OSC-router
*/

#include "Theme.hpp"

#include <QApplication>
#include <QColor>
#include <QPalette>

void applyTheme(bool dark)
{
    const QColor window(dark ? "#202124" : "#f4f5f7");
    const QColor base(dark ? "#17181a" : "#ffffff");
    const QColor alternateBase(dark ? "#1d1e21" : "#f7f8fa");
    const QColor button(dark ? "#2d2f33" : "#e9ebee");
    const QColor text(dark ? "#e8eaed" : "#202124");
    const QColor muted(dark ? "#8a8f98" : "#80868b");
    const QColor accent(dark ? "#4c8bf5" : "#1a66d6");

    // Other shades (borders, shadows) are derived from the button color.
    QPalette palette(button, window);
    palette.setColor(QPalette::WindowText, text);
    palette.setColor(QPalette::Text, text);
    palette.setColor(QPalette::ButtonText, text);
    palette.setColor(QPalette::Base, base);
    palette.setColor(QPalette::AlternateBase, alternateBase);
    palette.setColor(QPalette::ToolTipBase, button);
    palette.setColor(QPalette::ToolTipText, text);
    palette.setColor(QPalette::PlaceholderText, muted);
    palette.setColor(QPalette::Highlight, accent);
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::Link, accent);
    for (const auto role :
         {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        palette.setColor(QPalette::Disabled, role, muted);
    QApplication::setPalette(palette);
}
