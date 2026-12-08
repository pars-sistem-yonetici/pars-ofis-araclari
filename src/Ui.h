#pragma once

#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QStyle>

// Small shared builders so every page uses the same roles and variants the
// style sheet expects.
inline QLabel *uiLabel(const QString &text = {}, const char *role = nullptr)
{
    auto *label = new QLabel(text);
    if (role)
        label->setProperty("role", QString::fromLatin1(role));
    return label;
}

inline QPushButton *uiButton(const QString &text, const char *variant = nullptr)
{
    auto *button = new QPushButton(text);
    button->setAutoDefault(false);
    if (variant)
        button->setProperty("variant", QString::fromLatin1(variant));
    return button;
}

inline QFrame *uiCard()
{
    auto *card = new QFrame;
    card->setProperty("role", QString::fromLatin1("card"));
    return card;
}

// A dynamic property changed after the widget was shown needs a re-polish
// before the style sheet notices it.
inline void uiRepolish(QWidget *widget)
{
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}
