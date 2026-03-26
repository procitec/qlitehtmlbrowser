#include "testbrowser.h"
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QLineEdit>
#include <QtCore/QFileInfo>
#include <QtCore/QSignalBlocker>
#include <QtWidgets/QApplication>
#include <QtGui/QKeySequence>
// #include <QtPrintSupport/QPrinter>
#include <QtGui/QPainter>
#include <QtGui/QPdfWriter>
#include <QtCore/QDebug>
#include <QtWidgets/QStyle>
#include <QtWidgets/QStatusBar>
#include <QShortcut>

#include <cmath>

TestBrowser::TestBrowser()
{

  mBrowser = new QHelpBrowser( this );
  setCentralWidget( mBrowser );
  setSizePolicy( QSizePolicy::MinimumExpanding, QSizePolicy::MinimumExpanding );
  setMinimumSize( { 200, 150 } );
  resize( 1024, 768 );
  mBrowser->show();

  auto file_menu = mMenu.addMenu( "File" );

  auto action = new QAction( this );
  action->setText( tr( "Open File" ) );
  action->setShortcut( QKeySequence( QKeySequence::StandardKey::Open ) );
  file_menu->addAction( action );
  connect( action, &QAction::triggered, this, &TestBrowser::openHtml );

  action = new QAction( this );
  action->setText( tr( "Open QtHelp" ) );
  file_menu->addAction( action );
  connect( action, &QAction::triggered, this, &TestBrowser::openHelp );

  action = new QAction( this );
  action->setText( tr( "Quit" ) );
  action->setShortcut( QKeySequence( QKeySequence::StandardKey::Quit ) );
  file_menu->addAction( action );
  connect( action, &QAction::triggered, this, [this]() { close(); } );

  action = new QAction( this );
  action->setText( tr( "Reload" ) );
  action->setShortcut( QKeySequence::Refresh );
  connect( action, &QAction::triggered, mBrowser, &QHelpBrowser::reload );
  mToolBar.addAction( action );

  action = new QAction( this );
  action->setText( tr( "Print PDF" ) );
  file_menu->addAction( action );
  connect( action, &QAction::triggered, this, &TestBrowser::export2pdf );

  mUrl = new QLineEdit( this );
  mToolBar.addWidget( mUrl );
  connect( mUrl, &QLineEdit::editingFinished, this,
           [this]()
           {
             if ( mUrl )
               loadHtml( mUrl->text() );
           } );
  connect( mBrowser, &QLiteHtmlBrowser::sourceChanged, mUrl,
           [this]( const QUrl& url )
           {
             if ( mUrl )
             {
               QSignalBlocker signalBlocker{ mUrl };
               mUrl->setText( url.toString() );
             }
           } );

  mActHome = new QAction( style()->standardIcon( QStyle::SP_DirHomeIcon ), tr( "home" ), this );
  connect( mActHome, &QAction::triggered, this, [this]() { home(); } );
  mToolBar.addAction( mActHome );

  mActBackward = new QAction( style()->standardIcon( QStyle::QStyle::SP_ArrowBack ), tr( "backward" ), this );
  connect( mActBackward, &QAction::triggered, this, [this]() { backward(); } );
  mToolBar.addAction( mActBackward );

  mActForward = new QAction( style()->standardIcon( QStyle::QStyle::SP_ArrowForward ), tr( "forward" ), this );
  connect( mActForward, &QAction::triggered, this, [this]() { forward(); } );
  mToolBar.addAction( mActForward );

  mToolBar.addSeparator();

  mFindText = new QLineEdit( this );
  mToolBar.addWidget( mFindText );
  connect( mFindText, &QLineEdit::returnPressed, this,
           [this]()
           {
             if ( mFindText != nullptr )
             {
               findText( mFindText->text() );
             }
           } );

  auto* shortcut = new QShortcut( QKeySequence::StandardKey::Find, this );
  connect( shortcut, &QShortcut::activated, mFindText,
           [this]()
           {
             if ( mFindText )
             {
               mFindText->selectAll();
               mFindText->setFocus();
             }
           } );

  // Vorheriges mit Standard-Icon (Pfeil nach oben)
  mPreviousFindMatch = new QAction( style()->standardIcon( QStyle::SP_ArrowUp ), "Vorheriges", this );
  mPreviousFindMatch->setEnabled( false );
  mPreviousFindMatch->setShortcut( QKeySequence::StandardKey::FindPrevious );
  connect( mPreviousFindMatch, &QAction::triggered, this, [this]() { previousFindMatch(); } );
  mToolBar.addAction( mPreviousFindMatch );

  mNextFindMatch = new QAction( style()->standardIcon( QStyle::SP_ArrowDown ), "Nächstes", this );
  mNextFindMatch->setEnabled( false );
  mNextFindMatch->setShortcut( QKeySequence::StandardKey::FindNext );
  connect( mNextFindMatch, &QAction::triggered, this, [this]() { nextFindMatch(); } );
  mToolBar.addAction( mNextFindMatch );

  setMenuBar( &mMenu );
  addToolBar( Qt::TopToolBarArea, &mToolBar );
  mLastDirectory = QDir::current();

  auto collectionFile = QString( "%1/%2-%3.qhc" ).arg( QDir::tempPath(), qApp->applicationName(), QString::number( qApp->applicationPid() ) );
  mHelpEngine         = new QHelpEngine( collectionFile );
  mHelpEngine->setupData();
  mBrowser->setHelpEnginge( mHelpEngine );

  auto* statusbar = statusBar();
  mScale          = new QLabel();
  mScale->setText( mScaleText.arg( static_cast<int>( std::round( mBrowser->scale() * 100.0 ) ) ) );
  statusbar->addPermanentWidget( mScale );

  mSelection = new QLabel();
  mSelection->setText( QString() );

  statusbar->addWidget( mSelection );

  connect( mBrowser, &QHelpBrowser::scaleChanged, this,
           [this]() { mScale->setText( mScaleText.arg( static_cast<int>( std::round( mBrowser->scale() * 100.0 ) ) ) ); } );

  connect( mBrowser, &QHelpBrowser::selectionChanged, this,
           [this]()
           {
             auto text = mBrowser->selectedText();
             mSelection->setText( mSelectionText.arg( text.length() ) );
           } );
}

TestBrowser::~TestBrowser()
{
  mBrowser->setHelpEnginge( nullptr );
  delete mHelpEngine;
  mHelpEngine = nullptr;
}

void TestBrowser::setSearchPaths( const QStringList& paths )
{
  if ( mBrowser )
  {
    mBrowser->setSearchPaths( paths );
  }
}

void TestBrowser::loadHtml( const QString& html_file )
{
  if ( !html_file.isEmpty() )
  {
    QFileInfo fi( html_file );
    mLastDirectory.setPath( fi.absoluteDir().absolutePath() );
    auto url = QUrl::fromUserInput( html_file );
    if ( mBrowser )
    {
      mBrowser->setSource( url );
      setWindowTitle( QString( "%1 <%2>" ).arg( qApp->applicationDisplayName(), mBrowser->caption() ) );
      mUrl->setText( mBrowser->source().toString() );
    }
  }
}

void TestBrowser::openHtml()
{
  QString fileName = QFileDialog::getOpenFileName( this, tr( "Open HTML File" ), mLastDirectory.absolutePath(), tr( "HTML (*.html *.htm)" ) );

  if ( !fileName.isEmpty() )
  {
    loadHtml( fileName );
  }
}

void TestBrowser::loadQtHelp( const QString& qch_file )
{
  if ( !qch_file.isEmpty() )
  {
    auto ns = QHelpEngineCore::namespaceName( qch_file );
    mHelpEngine->unregisterDocumentation( ns );
    auto reg = mHelpEngine->registerDocumentation( qch_file );
    if ( reg )
    {
      loadHelp();
    }
  }
}

void TestBrowser::openHelp()
{
  QString fileName = QFileDialog::getOpenFileName( this, tr( "Open Help File" ), mLastDirectory.absolutePath(), tr( "Qt Help (*.qch)" ) );
  loadQtHelp( fileName );
}
void TestBrowser::loadHelp()
{
  if ( mHelpEngine )
  {
    auto nss = mHelpEngine->registeredDocumentations();
    if ( !nss.isEmpty() )
    {
      auto ns    = nss.first();
      auto files = mHelpEngine->files( ns, QStringList() );
      if ( !files.isEmpty() )
      {
        auto f = files.first();
        mBrowser->setSource( f );
        mUrl->setText( f.toString() );
      }
    }
  }
}

void TestBrowser::export2pdf()
{
#ifndef QT_NO_PRINTER
  //! [0]
  QFileDialog fileDialog( this, tr( "Export PDF" ) );
  fileDialog.setAcceptMode( QFileDialog::AcceptSave );
  fileDialog.setMimeTypeFilters( QStringList( "application/pdf" ) );
  fileDialog.setDefaultSuffix( "pdf" );
  if ( fileDialog.exec() )
  {
    auto files = fileDialog.selectedFiles();
    if ( !files.empty() )
    {
      QString fileName = files.first();

      QPdfWriter pdf( fileName );
      pdf.setPageSize( QPageSize( QPageSize::A4 ) );
      pdf.setPageOrientation( QPageLayout::Portrait );
      pdf.setPageMargins( { 10, 10, 10, 10 }, QPageLayout::Millimeter );
      mBrowser->print( &pdf );
    }
  }
#endif
}
void TestBrowser::findText( const QString& text )
{
  auto found = mBrowser->findText( text );
  mPreviousFindMatch->setEnabled( found > 0 );
  mNextFindMatch->setEnabled( found > 0 );
}

void TestBrowser::previousFindMatch()
{
  mBrowser->findPreviousMatch();
}

void TestBrowser::nextFindMatch()
{
  mBrowser->findNextMatch();
}

void TestBrowser::forward()
{
  mBrowser->forward();
}

void TestBrowser::backward()
{
  mBrowser->backward();
}

void TestBrowser::home()
{
  mBrowser->home();
}
