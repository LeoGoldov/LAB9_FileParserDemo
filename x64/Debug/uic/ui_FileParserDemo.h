/********************************************************************************
** Form generated from reading UI file 'FileParserDemo.ui'
**
** Created by: Qt User Interface Compiler version 6.8.3
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_FILEPARSERDEMO_H
#define UI_FILEPARSERDEMO_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QToolBar>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_FileParserDemoClass
{
public:
    QMenuBar *menuBar;
    QToolBar *mainToolBar;
    QWidget *centralWidget;
    QStatusBar *statusBar;

    void setupUi(QMainWindow *FileParserDemoClass)
    {
        if (FileParserDemoClass->objectName().isEmpty())
            FileParserDemoClass->setObjectName("FileParserDemoClass");
        FileParserDemoClass->resize(600, 400);
        menuBar = new QMenuBar(FileParserDemoClass);
        menuBar->setObjectName("menuBar");
        FileParserDemoClass->setMenuBar(menuBar);
        mainToolBar = new QToolBar(FileParserDemoClass);
        mainToolBar->setObjectName("mainToolBar");
        FileParserDemoClass->addToolBar(mainToolBar);
        centralWidget = new QWidget(FileParserDemoClass);
        centralWidget->setObjectName("centralWidget");
        FileParserDemoClass->setCentralWidget(centralWidget);
        statusBar = new QStatusBar(FileParserDemoClass);
        statusBar->setObjectName("statusBar");
        FileParserDemoClass->setStatusBar(statusBar);

        retranslateUi(FileParserDemoClass);

        QMetaObject::connectSlotsByName(FileParserDemoClass);
    } // setupUi

    void retranslateUi(QMainWindow *FileParserDemoClass)
    {
        FileParserDemoClass->setWindowTitle(QCoreApplication::translate("FileParserDemoClass", "FileParserDemo", nullptr));
    } // retranslateUi

};

namespace Ui {
    class FileParserDemoClass: public Ui_FileParserDemoClass {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_FILEPARSERDEMO_H
