
#include "fileloader.h"
#include "autoloader.h"
#include "../emuconfig/config.h"
#include "../../data/resource.h"
#include "../view/view.h"
#include "media.h"
#include "../tools/filepool.h"
#include "../config/archiveViewer.h"
#include "../states/states.h"
#include "../cmd/cmd.h"
#include "../firmware/manager.h"
#include "../thread/emuThread.h"
#include "../tools/diskGuesser.h"
#include "../view/status.h"
#include "../audio/manager.h"
#include "recentFiles.h"
#include "../emuconfig/layouts/system.h"
#include "../helper/fileHelper.h"
#include "../helper/miscHelper.h"

#define HideMouseIfWasBefore \
    if (mIsAcquiredBefore && !inputDriver->mIsAcquired() && view->fullScreen() && fileDialogPtr && fileDialogPtr->detached()) \
        inputDriver->mAcquire();

Fileloader* fileloader = nullptr;

Fileloader::Fileloader() {
    foregroundTimer.setInterval(150);

    foregroundTimer.onFinished = [this]() {
        foregroundTimer.setEnabled(false);

        if (fileDialogPtr && fileDialogPtr->visible())
            fileDialogPtr->setForeground();
    };
    queuePreview.status = 0;
}

Fileloader::~Fileloader() {
    for (auto recentFile : recentFiles)
        delete recentFile;
}

auto Fileloader::load(Emulator::Interface* emulator, Emulator::Interface::Media* media) -> void {
    auto group = media->group;
    auto suffix = group->suffix;
    auto settings = Program::getSettings( emulator );
    auto emuView = EmuConfigView::TabWindow::getView( emulator );
    auto prevMode = settings->get<unsigned>("dialog_preview_mode", dynamic_cast<LIBC64::Interface*>(emulator) ? PREV_DIALOG : PREV_OFF, {0,2});

    auto transImage = trans->getOrEmpty(group->name + "_image");
    if (transImage.empty())
        transImage = trans->get("cart_image", {{"%cart%", group->name}});

    auto transSelect = trans->getOrEmpty("select_" + group->name + "_image");
    if (transSelect.empty())
        transSelect = trans->get("select_cart_image", {{"%cart%", group->name}});

    if ((prevMode == PREV_SOFTWARE) && emuView && emuView->visible()) {
        emuView->setFocused();
    }

    if (group->isDisk()) {
        auto prgGroup = emulator->getPRGMediaGroup();
        if (prgGroup)
            GUIKIT::Vector::combine(suffix, prgGroup->suffix);
    }

    GUIKIT::Vector::combine(suffix, GUIKIT::File::suppportedCompressionExtensions());

    if (fileDialogPtr) {
        fileDialogPtr->close();
        delete fileDialogPtr;
        resetPreview( emulator );
    }

    fileDialogPtr = new GUIKIT::BrowserWindow;

    fileDialogPtr->setDefaultButtonText( trans->get("insert") );

    fileDialogPtr->setTemplateId( IDD_FILE_TEMPLATE );

    fileDialogPtr->resizeTemplate( true, -6 );

    fileDialogPtr->setTitle( transSelect );

    fileDialogPtr->setPath( preselectPath( settings, group->name ) );

    fileDialogPtr->setFilters({ GUIKIT::BrowserWindow::transformFilter(transImage, suffix ),
                                trans->get("all_files")});

    fileDialogPtr->setOnChangeCallback( [this, emulator, media](std::string file, bool multi) {

        return this->previewFile(file, emulator, media);
    } );

    fileDialogPtr->addCustomButton( trans->get("Autostart"), [this, emulator, media](std::vector<std::string> filePaths, unsigned selection) {
        if (filePaths.size() == 0)
            return false;
        std::string filePath = filePaths[0];
        if (filePath.empty())
            return false;

        unsigned _a = DO_AUTOLOAD;
        if (this->fileDialogPtr->hasChecked() && dynamic_cast<LIBC64::Interface*>(emulator))
            _a |= OVERRIDE_SPEEDER;

        return this->insertFile(emulator, media, filePath, _a, selection);
    }, IDC_BUTTON );

    //if ((prevMode != PREV_ALTERNATE) && group->isDrive() && dynamic_cast<LIBC64::Interface*>(emulator) ) {
    if (group->isDrive() && dynamic_cast<LIBC64::Interface*>(emulator) ) {
        fileDialogPtr->addCustomButton( trans->get("VDT Autostart"), [this, emulator, media](std::vector<std::string> filePaths, unsigned selection) {
            if (filePaths.size() == 0)
                return false;
            std::string filePath = filePaths[0];
            if (filePath.empty())
                return false;

            unsigned _a = DO_AUTOLOAD | USE_TRAPS;
            if (this->fileDialogPtr->hasChecked() && dynamic_cast<LIBC64::Interface*>(emulator))
                _a |= OVERRIDE_SPEEDER;

            return this->insertFile(emulator, media, filePath, _a, selection);
        }, IDC_BUTTON1 );
    }

    if (prevMode == PREV_DIALOG) {
        fileDialogPtr->addContentView(IDC_LIST, [this, media, emulator, settings](std::string filePath, unsigned selection) {
            auto _useTraps = false;

            if (dynamic_cast<LIBC64::Interface*>(emulator)) {
                if (media->group->isTape())
                    _useTraps = settings->get<bool>("autostart_tape_traps_on_dblclick", false);
                if (media->group->isDisk())
                    _useTraps = settings->get<bool>("autostart_traps_on_dblclick", false);
            }

            if (filePath.empty())
                return false;

            unsigned _a = DO_AUTOLOAD;
            if (_useTraps)
                _a |= USE_TRAPS;
            if (this->fileDialogPtr->hasChecked() && dynamic_cast<LIBC64::Interface*>(emulator))
                _a |= OVERRIDE_SPEEDER;

            return insertFile(emulator, media, filePath, _a, selection);
        });

        applyPreviewFont( emulator, settings->get<unsigned>("dialog_preview_fontsize", 11, {6, 14}) );
        fileDialogPtr->setContentViewWidth( settings->get<unsigned>("dialog_preview_width", 450, {200, 600}) );
        fileDialogPtr->setContentViewHeight( settings->get<unsigned>("dialog_preview_height", 200, {50, 400}) );

        auto videoManager = VideoManager::getInstance( emulator );
        unsigned foregroundColor = videoManager->getForegroundColor();
        unsigned backgroundColor = videoManager->getBackgroundColor();

        fileDialogPtr->setContentViewBackground( backgroundColor );
        fileDialogPtr->setContentViewForeground( foregroundColor );

        if (settings->get<bool>("software_preview_commodore_hi", true ))
            fileDialogPtr->setContentViewSelection( backgroundColor, foregroundColor );

        if (dynamic_cast<LIBAMI::Interface*>(emulator) )
            fileDialogPtr->setContentViewFirstRow( backgroundColor, foregroundColor );

        fileDialogPtr->setContentViewColorTooltips(true);
    }

    fileDialogPtr->setCallbacks( [this, emulator, media](std::vector<std::string> filePaths, unsigned selection) {
        if (filePaths.size()) {
            std::string filePath = filePaths[0];
            insertFile(emulator, media, filePath);
        }
    }, [this, emulator]() {
            this->resetPreview(emulator);
    } );

    fileDialogPtr->setWindow( *view ).setNonModal();

    if (group->isDisk() && dynamic_cast<LIBC64::Interface*>(emulator)) {
        if (emulator->getModelValue(LIBC64::Interface::ModelIdDriveFastLoader) || settings->get<unsigned>("use_firmware", 0))
            fileDialogPtr->addCheckButton(false, trans->getA("without speeder"), [settings](bool checked) {});
    }

    std::string filePath = fileDialogPtr->open();

    if (fileDialogPtr && fileDialogPtr->detached()) {
        return;
    }

    if (filePath.empty()) {
        if (GUIKIT::Application::loop)
            this->resetPreview(emulator);

        return;
    }

    insertFile(emulator, media, filePath);
}

auto Fileloader::anyLoad( Emulator::Interface* emulator, bool mIsAcquiredBefore ) -> void {
	auto settings = Program::getSettings( emulator );
    auto prevMode = settings->get<unsigned>("dialog_preview_mode", dynamic_cast<LIBC64::Interface*>(emulator) ? PREV_DIALOG : PREV_OFF, {0,2});
    bool trapped = false;
    if (dynamic_cast<LIBC64::Interface*>(emulator))
        trapped = settings->get("autostart_traps_on_dblclick", false) || settings->get("autostart_tape_traps_on_dblclick", false);

    auto emuView = EmuConfigView::TabWindow::getView( emulator );

    if ((prevMode == PREV_SOFTWARE) && emuView && emuView->visible()) {
        emuView->setFocused();
    }	    

    if (fileDialogPtr) {
        fileDialogPtr->close();
        resetPreview( emulator );
        delete fileDialogPtr;
    }

    fileDialogPtr = new GUIKIT::BrowserWindow;

    fileDialogPtr->setTemplateId( IDD_FILE_TEMPLATE );

    if (prevMode == PREV_DIALOG) {
        fileDialogPtr->addContentView( IDC_LIST, [this, settings, emulator, mIsAcquiredBefore](std::string filePath, unsigned selection) {
            if (filePath.empty())
                return false;

            settings->set<std::string>("anyload_path", GUIKIT::File::getPath( filePath ) );

            emuThread->lock(true);
            autoloader->init( {filePath}, Autoloader::Mode::AutoStartDblClick, selection );
            autoloader->setEmulator( emulator );
            if (this->fileDialogPtr->hasChecked() && dynamic_cast<LIBC64::Interface*>(emulator))
                autoloader->overrideSpeeder();
            autoloader->loadFiles();
            emuThread->unlock();

            this->resetPreview(emulator);

            HideMouseIfWasBefore

            return true;
        } );

        applyPreviewFont( emulator, settings->get<unsigned>("dialog_preview_fontsize", 11, {6, 14}) );
        fileDialogPtr->setContentViewWidth( settings->get<unsigned>("dialog_preview_width", 450, {200, 600}) );
        fileDialogPtr->setContentViewHeight( settings->get<unsigned>("dialog_preview_height", 200, {50, 400}) );

        auto videoManager = VideoManager::getInstance( emulator );
        unsigned foregroundColor = videoManager->getForegroundColor();
        unsigned backgroundColor = videoManager->getBackgroundColor();
        fileDialogPtr->setContentViewBackground( backgroundColor );
        fileDialogPtr->setContentViewForeground( foregroundColor );

        if (settings->get<bool>("software_preview_commodore_hi", true ))
            fileDialogPtr->setContentViewSelection( backgroundColor, foregroundColor );

        if (dynamic_cast<LIBAMI::Interface*>(emulator) )
            fileDialogPtr->setContentViewFirstRow( backgroundColor, foregroundColor );

        fileDialogPtr->setContentViewColorTooltips(true);
    }

    fileDialogPtr->setPath( settings->get<std::string>( "anyload_path", "") );

    fileDialogPtr->setFilters({trans->get("all_files")});

    fileDialogPtr->setOnChangeCallback( [this, emulator](std::string file, bool multi) {

        if (multi && dynamic_cast<LIBAMI::Interface*>(emulator)) {
            // amiga disk / harddisk multi selection
            auto mediaGroups = emulator->getDriveMediaGroups();
            std::vector<GUIKIT::BrowserWindow::Listing> out;
            auto extension = GUIKIT::String::getExtension(file, "exe", 2);
            GUIKIT::String::toLowerCase(extension);
            auto parts = GUIKIT::String::split(extension, '.');

            for (auto& part : parts) {
                for (auto mediaGroup : mediaGroups) {
                    if (GUIKIT::Vector::find(mediaGroup->suffix, part)) {
                        for (auto media : mediaGroup->media)
                            out.push_back({ media.name });
                    }
                }

                if (out.size())
                    break;
            }
            return out;
        }

        return this->previewFile(file, emulator);
    } );

    fileDialogPtr->addCustomButton( trans->get("insert"), [this, emulator, settings, mIsAcquiredBefore](std::vector<std::string> filePaths, unsigned selection) {
        if (filePaths.size() == 0)
            return false;
        std::string filePath = filePaths[0];
        if (filePath.empty())
            return false;

        settings->set<std::string>("anyload_path", GUIKIT::File::getPath( filePath ) );

        emuThread->lock(true);
        autoloader->init( filePaths, Autoloader::Mode::Open );
        autoloader->setEmulator( emulator );
        if (this->fileDialogPtr->hasChecked() && dynamic_cast<LIBC64::Interface*>(emulator))
            autoloader->overrideSpeeder();
        autoloader->loadFiles();
        emuThread->unlock();

        resetPreview(emulator);

        HideMouseIfWasBefore

        return true;
    }, IDC_BUTTON );

    if (dynamic_cast<LIBC64::Interface*>(emulator) ) {
        fileDialogPtr->addCustomButton( trans->get( "VDT Autostart" ), [this, emulator, settings, mIsAcquiredBefore](std::vector<std::string> filePaths, unsigned selection) {
            if (filePaths.size() == 0)
                return false;
            std::string filePath = filePaths[0];
            if (filePath.empty())
                return false;
            settings->set<std::string>("anyload_path", GUIKIT::File::getPath( filePath ) );

            emuThread->lock(true);
            autoloader->init( {filePath}, Autoloader::Mode::AutoStartSecondary, selection );
            autoloader->setEmulator( emulator );
            if (this->fileDialogPtr->hasChecked() && dynamic_cast<LIBC64::Interface*>(emulator))
                autoloader->overrideSpeeder();
            autoloader->loadFiles();
            emuThread->unlock();

            resetPreview(emulator);

            HideMouseIfWasBefore

            return true;
        }, IDC_BUTTON1 );
		
        if (trapped) {
            fileDialogPtr->addCustomButton( trans->get( "Autostart" ), [this, emulator, settings, mIsAcquiredBefore](std::vector<std::string> filePaths, unsigned selection) {
                if (filePaths.size() == 0)
                    return false;
                std::string filePath = filePaths[0];
                if (filePath.empty())
                    return false;
                settings->set<std::string>("anyload_path", GUIKIT::File::getPath( filePath ) );

                emuThread->lock(true);
                autoloader->init( {filePath}, Autoloader::Mode::AutoStartPrimary, selection );
                autoloader->setEmulator( emulator );
                if (this->fileDialogPtr->hasChecked() && dynamic_cast<LIBC64::Interface*>(emulator))
                    autoloader->overrideSpeeder();
                autoloader->loadFiles();
                emuThread->unlock();

                resetPreview(emulator);

                HideMouseIfWasBefore

                return true;
            }, IDC_BUTTON2 );
        }
    }

    fileDialogPtr->setCallbacks( [this, emulator, settings, mIsAcquiredBefore](std::vector<std::string> filePaths, unsigned selection) {
        if (filePaths.size()) {
            std::string filePath = filePaths[0];
            settings->set<std::string>("anyload_path", GUIKIT::File::getPath(filePath));

            emuThread->lock(true);
            autoloader->init(filePaths, Autoloader::Mode::AutoStartDblClick, selection);
            autoloader->setEmulator( emulator );
            if (this->fileDialogPtr->hasChecked() && dynamic_cast<LIBC64::Interface*>(emulator))
                autoloader->overrideSpeeder();
            autoloader->loadFiles();
            emuThread->unlock();
        }
        resetPreview(emulator);

        HideMouseIfWasBefore

    }, [this, emulator, mIsAcquiredBefore]() {
        this->resetPreview(emulator);

        if (view) {
            view->setForeground();
            view->setFocused();
        }

        HideMouseIfWasBefore
    } );

    fileDialogPtr->resizeTemplate( true, -6 );   

    std::string buttonTxt = "Autostart";
    if (trapped) {
        fileDialogPtr->hideOkButton();
        buttonTxt = "Ok";
    }
	
	fileDialogPtr->setDefaultButtonText( trans->get( buttonTxt ) );
	
	//fileDialogPtr->setDefaultButtonTooltip( tooltip );

    fileDialogPtr->setWindow( *view ).setNonModal();

    std::vector<std::string> filePaths;

    if (dynamic_cast<LIBC64::Interface*>(emulator)) {
        fileDialogPtr->setTitle(trans->get("select image"));

        if (emulator->getModelValue(LIBC64::Interface::ModelIdDriveFastLoader) || settings->get<unsigned>("use_firmware", 0))
            fileDialogPtr->addCheckButton(false, trans->getA("without speeder"), [settings](bool checked) {}, GUIKIT::BrowserWindow::CheckButton::Mode::Default, trans->getA("prevent speeder tooltip"));
        
        std::string filePath = fileDialogPtr->open();
        filePaths.push_back(filePath);
    } else {
        fileDialogPtr->setTitle(trans->get("select image multi"));
        fileDialogPtr->addCheckButton(settings->get<bool>("loader_order_selected", false), trans->get("order selected"), [settings](bool checked) {
            settings->set<bool>( "loader_order_selected", checked );
        }, GUIKIT::BrowserWindow::CheckButton::Mode::OrderBySelected);
        fileDialogPtr->setContentViewHint( trans->get("multi file selection"), trans->get("swapper multi hint tooltip") );

        filePaths = fileDialogPtr->openMulti();
    }

    if (fileDialogPtr && fileDialogPtr->detached()) {
        // cocoa/gtk don't block for modeless dialog
        // it handles OK state in callback
        return;
    }

    if ( filePaths.size() && !filePaths[0].empty() ) {
        settings->set<std::string>("anyload_path", GUIKIT::File::getPath( filePaths[0] ) );

        emuThread->lock(true);
        autoloader->init( filePaths, Autoloader::Mode::AutoStartDblClick, fileDialogPtr ? fileDialogPtr->getContentViewSelection() : 0 );
        autoloader->setEmulator( emulator );
        if (fileDialogPtr->hasChecked() && dynamic_cast<LIBC64::Interface*>(emulator))
            autoloader->overrideSpeeder();
        autoloader->loadFiles();
        emuThread->unlock();
    } else if (view) {
        view->setFocused(100);
    }

    resetPreview(emulator);
    view->setForeground();
    view->setFocused();
    if (mIsAcquiredBefore && view->fullScreen())
        inputDriver->mAcquire();
}

auto Fileloader::applyPreviewFont(Emulator::Interface* emulator, unsigned fontSize) -> void {
    auto customFont = GUIKIT::Window::getCustomFont(emulator);

    if (customFont)
        fileDialogPtr->setContentViewFont(customFont->name + ", " + std::to_string(fontSize + customFont->sizeAdjust));
    else {
        fileDialogPtr->setContentViewFont(GUIKIT::Font::system(fontSize));
    }

    fileDialogPtr->setSpacing( !customFont || !dynamic_cast<LIBC64::Interface*>(emulator) ? 2 : 0 );
}

auto Fileloader::previewFile( std::string filePath, Emulator::Interface* emulator, Emulator::Interface::Media* media ) -> std::vector<GUIKIT::BrowserWindow::Listing> {
    Emulator::Interface::MediaGroup* mediaGroup = nullptr;

    if (media)
        mediaGroup = media->group;

    std::unique_lock<std::mutex> lck(previewMutex);
    uint8_t _status = queuePreview.status;
    queuePreview.emulator = emulator;
    queuePreview.filePath = filePath;
    queuePreview.media = media;
    queuePreview.status = 3;
    queuePreview.listings = {};
    lck.unlock();

    if (!previewTimer.onFinished) {
        previewTimer.onFinished = [this]() {
            std::unique_lock<std::mutex> lck(previewMutex);
            Emulator::Interface* emulator = queuePreview.emulator;
            auto prevMode = Program::getSettings( emulator )->get<unsigned>("dialog_preview_mode", dynamic_cast<LIBC64::Interface*>(emulator) ? PREV_DIALOG : PREV_OFF, {0,2});
            uint8_t _status = queuePreview.status;
            std::string filePath = queuePreview.filePath;
            Emulator::Interface::Media* media = queuePreview.media;
            std::vector<GUIKIT::BrowserWindow::Listing> listings = queuePreview.listings;
            lck.unlock();

            if ( (_status & 0xc) == 0) {
                return; // keep waiting
            }

            if (_status & 4) {
                if (queuePreview.lastMedia)
                    resetPreview(emulator);

            } else {

                if (queuePreview.lastMedia && (queuePreview.lastMedia != media))
                    resetPreview(emulator);

                Emulator::Interface::MediaGroup* group = media->group;

                auto emuView = EmuConfigView::TabWindow::getView( emulator, prevMode == PREV_SOFTWARE );
                if (emuView) {
                    if (!emuView->mediaLayout && (prevMode == PREV_SOFTWARE))
                        emuView->prepareLayout( EmuConfigView::TabWindow::Layout::Media);

                    if(emuView->mediaLayout)
                        emuView->mediaLayout->fillListing(media, listings, !queuePreview.lastMedia);
                }

                queuePreview.lastMedia = media;

                if (emuView && emuView->mediaLayout && (prevMode != PREV_OFF) )
                    emuView->mediaLayout->showMediaGroupLayout(group);

                if (fileDialogPtr)
                    fileDialogPtr->setListings(listings);

                if ((queuePreview.status & 16) && listings.size()) {
                    Program::getSettings( emulator )->set<std::string>("anyload_path", GUIKIT::File::getPath(filePath));
                }

                if ((prevMode == PREV_SOFTWARE) && emuView) {
                    emuView->setLayout( EmuConfigView::TabWindow::Layout::Media );

                    if ( !emuView->visible() ) {
                        emuView->setVisible();
                        emuView->setFocused();
                        foregroundTimer.setEnabled();
                    } else if ( emuView->minimized() ) {
                        emuView->restore();
                        foregroundTimer.setEnabled();
                    } else if ( GUIKIT::Application::isWinApi() && !emuView->focused() && view->fullScreen() ) {
                        emuView->setForeground();
                        if (fileDialogPtr && fileDialogPtr->visible())
                            fileDialogPtr->setForeground();
                    }
                }
            }

            queuePreview.status = 0;
            previewTimer.setEnabled(false);
        };
    }
    if (!previewTimer.enabled()) {
        previewTimer.setInterval( 20 );
        previewTimer.setEnabled();
    }

    if (_status & 1)
        return {};

    std::thread worker( [this] {

        while(1) {
            queuePreview.status &= ~2;
            GUIKIT::File file;
            std::string fileName;
            std::string filePath;
            Emulator::Interface* emulator;
            Emulator::Interface::Media* media;
            std::string extension;
            Emulator::Interface::MediaGroup* group = nullptr;
            std::vector<Emulator::Interface::Listing> listings;

            std::unique_lock<std::mutex> lck(previewMutex);
            emulator = queuePreview.emulator;
            filePath = queuePreview.filePath;
            media = queuePreview.media;
            lck.unlock();

            file.setFile( filePath );
            file.setReadOnly();
            auto items = file.scanArchive();

            if ((file.getSize() == 0) || (items.size() != 1)) {
                if (queuePreview.status & 2)
                    continue;

                queuePreview.status &= ~1;
                queuePreview.status |= 4;
                break;
            }

            fileName = items[0].info.name;
            queuePreview.fileName = fileName;
            extension = GUIKIT::String::getExtension(fileName, "exe");
            GUIKIT::String::toLowerCase( extension );

            for(auto& mediaGroup : emulator->mediaGroups) {

                if (media && (media->group != &mediaGroup) )
                    continue;

                if (mediaGroup.isDisk()) {
                    if ( GUIKIT::Vector::find( mediaGroup.suffix, extension ) ) {
                        listings = emulator->getDiskPreview(file.archiveData(0), file.archiveDataSize(0), media);
                        group = &mediaGroup;
                        break;
                    } else if (media) {
                        auto prgGroup = emulator->getPRGMediaGroup();
                        if (prgGroup && GUIKIT::Vector::find(prgGroup->suffix, extension)) {
                            listings = emulator->getProgramPreview(file.archiveData(0), file.archiveDataSize(0));
                            group = &mediaGroup;
                            break;
                        }
                    }
                }

                if (mediaGroup.isHardDisk()) {
                    if (GUIKIT::Vector::find(mediaGroup.suffix, extension)) {
                        Emulator::Interface::Media previewMedia;
                        previewMedia.guid = uintptr_t(&file);
                        previewMedia.id = media ? media->id : 0;
                        listings = emulator->getHardDiskPreview(!file.isArchived() ? nullptr : file.archiveData(0), file.archiveDataSize(0), &previewMedia);
                        group = &mediaGroup;
                        break;
                    }
                }

                if (mediaGroup.isTape()) {                    
                    if ( GUIKIT::Vector::find( mediaGroup.suffix, extension ) ) {
                        listings = emulator->getTapePreview(file.archiveData(0), file.archiveDataSize(0), media);
                        group = &mediaGroup;
                        break;
                    }
                }

                if (mediaGroup.isProgram()) {
                    if ( GUIKIT::Vector::find( mediaGroup.suffix, extension ) ) {
                        listings = emulator->getProgramPreview(file.archiveData(0), file.archiveDataSize(0));
                        group = &mediaGroup;
                        break;
                    }
                }

                if (mediaGroup.isExpansion()) {
                    if (GUIKIT::Vector::find(mediaGroup.suffix, extension)) {
                        listings = emulator->getExpansionPreview(file.archiveData(0), file.archiveDataSize(0));
                        group = &mediaGroup;
                        break;
                    }
                }
            }

            if (!group) {
                if (queuePreview.status & 2)
                    continue;

                queuePreview.status &= ~1;
                queuePreview.status |= 4;
                break;
            }

            auto convertedListings = convertListing( emulator, listings );

            lck.lock();
            queuePreview.listings = convertedListings;
            if (!media) {
                queuePreview.media = group->selected ? group->selected : &group->media[0];
                queuePreview.status |= 16;
            }
            lck.unlock();

            if (!(queuePreview.status & 2)) {
                queuePreview.status &= ~1;
                queuePreview.status |= 8;
                break;
            }
        }
    });
    worker.detach();
    return {};
}

auto Fileloader::eject(Emulator::Interface* emulator, Emulator::Interface::Media* media) -> void {
    auto mediaGroup = media->group;
    auto useExpansion = emulator->getExpansion();
    auto insertedExpansion = emulator == activeEmulator && useExpansion && useExpansion->mediaGroup == mediaGroup;
    bool mediaIsRam = media->type == Emulator::Interface::Media::MemoryType::RAM || media->type == Emulator::Interface::Media::MemoryType::SRAM;

    if (!mediaGroup->isExpansion() || (insertedExpansion && (mediaIsRam || (media->parent && (mediaGroup->selected == media->parent))))) {
        emulator->ejectMedium(media);
        filePool->assign( _ident(emulator, media->name), nullptr);
        if (!cmd->noGui)
            States::getInstance( emulator )->updateImage( nullptr, media );
    } else {
        if (!cmd->noGui)
            States::getInstance(emulator)->forcePowerNextLoad = true;
    }

    media->guid = (uintptr_t)nullptr;

    if (view && activeEmulator && media->group->isTape())
        view->updateTapeIcons();

    filePool->assign( _ident(emulator, media->name + "store"), nullptr);
    filePool->unloadOrphaned();

    auto fSetting = FileSetting::getInstance(emulator, _underscore(media->name) );
    fSetting->init(false);

    auto emuView = EmuConfigView::TabWindow::getView( emulator );

    if (emuView && emuView->mediaLayout) {
        emuView->mediaLayout->ejectImage( media );
    }
}

auto Fileloader::insertFile( Emulator::Interface* emulator, Emulator::Interface::Media* media, std::string filePath, unsigned flags, unsigned selection ) -> bool {

    auto settings = Program::getSettings( emulator );
    auto emuView = EmuConfigView::TabWindow::getView( emulator );

    GUIKIT::File* file = filePool->get(filePath);
    if (!file)
        return false;

    if ((flags & DONT_REMEMBER_FOLDER) == 0) {
        auto folderPath = GUIKIT::File::buildRelativePath(file->getPath());
        settings->set<std::string>(_underscoreEx(media->group->name) + "_folder_auto", folderPath);
    }

    if (!file->exists() || !file->getSize()) {
        FileHelper::errorOpen(file, nullptr, emuView ? emuView->message : view->message);
        return false;
    }

    auto& items = file->scanArchive();

    if (archiveViewer) {
        archiveViewer->onCallback = [this, media, emulator, flags, selection, settings](GUIKIT::File* file, GUIKIT::File::Item* item) {
            auto emuView = EmuConfigView::TabWindow::getView( emulator );

            if (!item || (item->info.size == 0) )
                return FileHelper::errorOpen( file, item, emuView ? emuView->message : view->message );

            emuThread->lock(true);
            if (emuView && emuView->mediaLayout)
                emuView->mediaLayout->insertImage(media, file, item);
            else
                insertImage( emulator, media, file, item );

            if (media->group->isDrive()) {
                autoloader->setOnlyForFirstDrive(emulator, media);
                settings->set<int>("swap_pos", -1, false);
            }

            if (flags & DO_AUTOLOAD) {
                autoload(emulator, media, selection, flags & USE_TRAPS, flags & OVERRIDE_SPEEDER);
            } else if (autoloader->activateDrive( emulator, media->group, 1 ))
                program->power( emulator, false );

            emuThread->unlock();
        };
        archiveViewer->allowNativeArchive(dynamic_cast<LIBAMI::Interface*>(emulator) ? media->group : nullptr);
        archiveViewer->preferSuffixes({media->group});
        archiveViewer->setView(file, items);
    } else {
        emuThread->lock(true);
        insertImage( emulator, media, file, findSuitableItem(items, media->group) );
        emuThread->unlock();
    }

    return true;
}

auto Fileloader::autoload(Emulator::Interface* emulator, Emulator::Interface::Media* media, unsigned selection, bool trapped, bool forceOverrideSpeeder) -> void {
    auto mediaGroup = media->group;
    auto settings = Program::getSettings( emulator );
    auto emuView = EmuConfigView::TabWindow::getView( emulator );

    autoloader->set(emulator, media, trapped, selection);

    if (mediaGroup->isDrive()) {
        autoloader->activateDrive( emulator, mediaGroup, 1 );
    }

    if (mediaGroup->isExpansion()) {
        settings->set<unsigned>("expansion", mediaGroup->expansion->id);
        if (emuView && emuView->systemLayout)
            emuView->systemLayout->setExpansion( mediaGroup->expansion );
    }

    if (!mediaGroup->isExpansion())
        MiscHelper::removeExpansion(emulator, true);

    program->power( emulator );

    if (statusHandler && mediaGroup->isExpansion() && activeEmulator->isExpansionUnsupported())
        statusHandler->setMessage(trans->getA("unsupported cartridge"), true);

    bool forceStandardKernal = false;
    if (media->group->isTape()) {
        forceStandardKernal = settings->get<bool>("autostart_tape_standard_kernal", false);
    }

    auto useExpansion = emulator->getExpansion();

    if (!dynamic_cast<LIBC64::Interface*>(emulator) )
        trapped = false;
    else if (trapped && (useExpansion && !useExpansion->isEmpty() && !useExpansion->isFastloader() && !useExpansion->isRS232() && !useExpansion->isTurboCart()))
        trapped = false;

    bool trapsWithSpeeder = trapped && mediaGroup->isDisk() && settings->get<bool>("autostart_speeder_traps", false);
    uint8_t options = (uint8_t)trapped;
    if (forceOverrideSpeeder) options |= 0x80;
    else if (trapped) {
        if (!trapsWithSpeeder)  options |= 0x80;
        else                    options |= 2;
    }

    if (forceStandardKernal || trapped || forceOverrideSpeeder) {
        auto fManager = FirmwareManager::getInstance( emulator );
        if (fManager->getStoreLevelInUse() > 0)
            fManager->insertDefault( trapsWithSpeeder );
    }

    if (mediaGroup->selected)
        emulator->selectListing(mediaGroup->selected, selection, "", options);
    else
        emulator->selectListing(media, selection, "", options);

    if (audioManager)
        audioManager->drive.reset(mediaGroup, true);

    if (emuView) {
        auto fSetting = FileSetting::getInstance(emulator, _underscore(media->name) );
        if (fSetting)
            FileHelper::updateSaveIdent(emulator, fSetting);
    }

    if (mediaGroup->isTape())
        view->updateTapeIcons(Emulator::Interface::TapeMode::Play);

    view->setFocused(100);

    if (mediaGroup->isDrive()) {
        program->initAutoWarp(mediaGroup);
        settings->set<int>("swap_pos", -1, false);
    }
}

auto Fileloader::updateFileSetting(FileSetting* fSetting, GUIKIT::File* file, GUIKIT::File::Item* item ) -> void {
    auto path = GUIKIT::File::buildRelativePath(file->getFile());
    std::string fName = file->getFileName( item );
    if (file->isArchived())
        fName = file->getFileName( ) + " - " + fName;

    fSetting->setPath(path, !cmd->autoload);
    fSetting->setFile(fName, !cmd->autoload);
    fSetting->setId(item->id, !cmd->autoload);
}

auto Fileloader::insertImage(Emulator::Interface* emulator, Emulator::Interface::Media* media, GUIKIT::File* file, GUIKIT::File::Item* item, int options) -> void {
    bool fromState = options & 1;
    bool dontUpdateSelected = options & 2;
    if (!item)
        return;
    auto mediaGroup = media->group;

    auto settings = Program::getSettings( emulator );

    auto fSetting = FileSetting::getInstance( emulator, _underscore(media->name ) );

    unsigned size = file->archiveDataSize(item->id);

    auto data = mediaGroup->isHardDisk() && !file->isArchived() ? nullptr : file->archiveData(item->id);

    auto useExpansion = emulator->getExpansion();

    auto insertedExpansion = emulator == activeEmulator && useExpansion && useExpansion->mediaGroup == mediaGroup;

    bool mediaIsRam = media->type == Emulator::Interface::Media::MemoryType::RAM || media->type == Emulator::Interface::Media::MemoryType::SRAM;

    bool updateGenericFileList = !media->parent && (mediaGroup->isProgram() || !mediaIsRam);

    if (!mediaGroup->isExpansion() || (insertedExpansion && (mediaIsRam || (media->parent && (mediaGroup->selected == media->parent))))) {
        emulator->ejectMedium(media);
        updateFileSetting(fSetting, file, item);
        media->guid = uintptr_t(file);

        emulator->insertMedium(media, data, size);
        emulator->writeProtect(media, fSetting->writeProtect);
        if (!mediaGroup->isProgram())
            filePool->assign(_ident(emulator, media->name), file);

        if (mediaGroup->isHardDisk() && mediaGroup->expansion->pcbs.size())
            settings->set<unsigned>(_underscore(media->name) + "_pcb", 0);

        if (!cmd->noGui)
            States::getInstance(emulator)->updateImage(fSetting, media);
    } else {
        auto ext = GUIKIT::String::getExtension(file->getFile(), "bin");
        GUIKIT::String::toLowerCase(ext);
        if (ext != "crt")
            updateGenericFileList = false;

        if (mediaGroup->expansion->pcbs.size())
            settings->set<unsigned>( _underscore(media->name) + "_pcb", 0);

        updateFileSetting(fSetting, file, item);

        if (!cmd->noGui)
            States::getInstance(emulator)->forcePowerNextLoad = true;
    }

    auto recentFile = getRecentFile(emulator);

    if (!cmd->autoload) {
        RecentFiles::FileIdent fI{GUIKIT::File::buildRelativePath(file->getFile()), fSetting->file, item->id};
        recentFile->add(mediaGroup, media->parent != nullptr, fI, updateGenericFileList);
    }
    if (view)
        view->updateRecentList(emulator);

    emulator->getListing(media);

    if (!fromState && view && activeEmulator && mediaGroup->isTape())
        view->updateTapeIcons();

    if (!dontUpdateSelected && mediaGroup->selected && !media->parent ) {
        mediaGroup->selected = media;
        settings->set<unsigned>(_underscore(mediaGroup->name) + "_selected", media->id);
    }

    if (!mediaGroup->isProgram())
        filePool->assign(_ident(emulator, media->name + "store"), file);

    filePool->unloadOrphaned();

    if (!cmd->noGui) {
        if (!fromState && mediaGroup->isDrive() && fSetting)
            FileHelper::updateSaveIdent( emulator, fSetting );
    }
}

auto Fileloader::convertListing( Emulator::Interface* emulator, std::vector<Emulator::Interface::Listing>& emuListings ) -> std::vector<GUIKIT::BrowserWindow::Listing> {

    std::vector<GUIKIT::BrowserWindow::Listing> list;
    auto customFont = GUIKIT::Window::getCustomFont(emulator);
    auto settings = Program::getSettings( emulator );

    bool useTooltips = settings->get<bool>("software_preview_tooltips", true );

    for (auto& listing : emuListings) {

        GUIKIT::BrowserWindow::Listing browserListing;

        std::vector<uint8_t> utf8;

        for (auto& code : listing.line ) {

            unsigned useCode = code;
            if (customFont)
                useCode |= customFont->modifier;

            GUIKIT::Utf8::encode(useCode, utf8);
        }

        browserListing.entry = std::string((const char*) utf8.data(), utf8.size());

        if (useTooltips) {
            utf8.clear();

            for (auto& code : listing.loadCommand ) {

                unsigned useCode = code;
                if (customFont)
                    useCode |= customFont->modifier;

                GUIKIT::Utf8::encode(useCode, utf8);
            }

            browserListing.tooltip = std::string((const char*) utf8.data(), utf8.size());
        }

        list.push_back( browserListing );
    }

    return list;
}

auto Fileloader::resetPreview(Emulator::Interface* emulator, bool light) -> void {
    auto emuView = EmuConfigView::TabWindow::getView( emulator );

    if (emuView && emuView->mediaLayout)
        emuView->mediaLayout->resetPreview(light);

    queuePreview.lastMedia = nullptr;
    queuePreview.status = 0;
    previewTimer.setEnabled(false);
}

auto Fileloader::insertCurrentPreview(Emulator::Interface::MediaGroup* mediaGroup) -> void {
    if (fileDialogPtr && fileDialogPtr->visible()) {
        fileDialogPtr->close();
        delete fileDialogPtr;
        fileDialogPtr = nullptr;

        if (queuePreview.lastMedia && queuePreview.lastMedia->group == mediaGroup) {
            emuThread->lock(); // important
            insertFile(queuePreview.emulator, queuePreview.lastMedia, queuePreview.filePath, DONT_REMEMBER_FOLDER);
        }
    }
}

auto Fileloader::preselectPath( GUIKIT::Settings* settings, std::string& groupName ) -> std::string {
    std::string baseFolderIdent = _underscoreEx(groupName) + "_folder_auto";
    auto path = settings->get<std::string>( baseFolderIdent, "" );
    return GUIKIT::File::resolveRelativePath(path);
}

auto Fileloader::loadSettings(Emulator::Interface* emulator) -> void {

    for(auto& group : emulator->mediaGroups) {
        for(auto& media : group.media) {
            auto fSetting = FileSetting::getInstance(emulator, _underscore(media.name) );
            fSetting->update();
        }
    }

    // swapper
    for (unsigned i = 1; i < SWAPPER_SLOTS; i++) {
        auto fSetting = FileSetting::getInstance( emulator, "swapper_" + std::to_string( i ) );
        fSetting->update();
    }
}

auto Fileloader::getSwapPos(Emulator::Interface* emulator) -> unsigned {
    auto settings = Program::getSettings( emulator );
    Emulator::Interface::Media* media = autoloader->getLatestDrive(emulator);
    if (media->group->isDisk()) {
        auto mediaId = settings->get<unsigned>("access_floppy", 0u, {0u, 3u});
        auto media2 = emulator->getEnabledDisk(mediaId);
        if (media2)
            media = media2;
    }

    auto fSetting = FileSetting::getInstance( activeEmulator, _underscore(media->name ) );
    if (fSetting->path.empty())
        return 0;

    DiskGuesser diskGuesser(fSetting->path);
    return diskGuesser.getDiskPos(fSetting->id);
}

auto Fileloader::getSwapMedia(Emulator::Interface* emulator, int swapPos, FileSetting* fSetting) -> Emulator::Interface::Media* {
    auto settings = Program::getSettings( emulator );
    Emulator::Interface::Media* media = nullptr;

    if (fSetting->path.empty() || (swapPos == 0) ) {
        media = autoloader->getLatestDrive(emulator);
    } else {
        std::string fileSuffix = GUIKIT::String::getExtension(fSetting->file, "exe");
        GUIKIT::String::toLowerCase( fileSuffix );

        auto driveGroups = emulator->getDriveMediaGroups();
        for (auto group: driveGroups) {
            for (auto& suffix: group->suffix) {
                if (suffix == fileSuffix) {
                    media = &group->media[0];
                    break;
                }
            }
            if (media)
                break;
        }
    }

    if (media && media->group->isDisk()) {
        auto mediaId = settings->get<unsigned>("access_floppy", 0u, {0u, 3u});
        auto media2 = emulator->getEnabledDisk(mediaId);
        if (media2)
            media = media2;
    }

    return media;
}

auto Fileloader::insertSwapDisk(Emulator::Interface* emulator, unsigned swapPos) -> Emulator::Interface::Media* {
    GUIKIT::File* file;
    Program::getSettings( emulator )->set<int>("swap_pos", swapPos, false);
    FileSetting* fSetting = FileSetting::getInstance( emulator, "swapper_" + std::to_string(swapPos) );
    Emulator::Interface::Media* media = getSwapMedia(emulator, swapPos, fSetting);
    if (!media)
        return nullptr;

    FileSetting fs;
    if (fSetting->path.empty() || (swapPos == 0) ) {
        fSetting = &fs;
        // auto create
        auto srcSetting = FileSetting::getInstance(emulator, _underscore(media->name) );

        if (srcSetting->path.empty() && (&media->group->media[0] != media) ) {
            srcSetting = FileSetting::getInstance(emulator, _underscore(media->group->media[0].name) );
            if (srcSetting->path.empty())
                return nullptr;
        }

        if (srcSetting->path.empty())
            return nullptr;

        DiskGuesser diskGuesser( srcSetting->path );
        auto result = diskGuesser.search( swapPos, srcSetting->id );

        if (!result.isEmpty()) {
            fSetting->file = result.fileName;
            fSetting->path = result.filePath;
            fSetting->id = result.archivePos;
            fSetting->writeProtect = false;
        }
    }

    file = filePool->get(GUIKIT::File::resolveRelativePath(fSetting->path));

    GUIKIT::File::Item item;
    item.id = fSetting->id;
    item.info.name = fSetting->file;

    if (!file || !file->exists() || !file->getSize() || (file->archiveData(fSetting->id) == nullptr)) {
        statusHandler->setMessage(trans->get("file_open_error", {{ "%path%", fSetting->file }}), true);
        return nullptr;
    }

    filePool->assign( _ident(emulator, "swapper_" + std::to_string(swapPos)), file);

    auto fSetting2 = FileSetting::getInstance( emulator, _underscore(media->name ) );
    fSetting2->setWriteProtect(fSetting->writeProtect);

    auto emuView = EmuConfigView::TabWindow::getView( emulator );
    if (emuView && emuView->mediaLayout)
        emuView->mediaLayout->insertImage( media, file, &item );
    else
        insertImage( emulator, media, file, &item );

    autoloader->setOnlyForFirstDrive(emulator, media);

    statusHandler->setMessage( trans->get("insert drive", {{"%drive%", media->name},{"%file%", fSetting->file}}) );

    return media;
}

auto Fileloader::getRecentFile(Emulator::Interface* emulator) -> RecentFiles* {
    for (auto recentFile : recentFiles) {
        if (recentFile->emulator == emulator)
            return recentFile;
    }

    auto _ident = emulator->ident;
    GUIKIT::String::toLowerCase(_ident);

    std::string path = FileHelper::generatedFolder("") + _ident + "_recent.ini";

    auto recentFile = new RecentFiles(emulator, path);
    recentFiles.push_back(recentFile);
    return recentFile;
}

auto Fileloader::findSuitableItem(std::vector<GUIKIT::File::Item>& items, Emulator::Interface::MediaGroup* group) -> GUIKIT::File::Item* {
    std::vector<Emulator::Interface::MediaGroup*> groups;
    groups.push_back(group);
    return findSuitableItem(items, groups);
}

auto Fileloader::findSuitableItem(std::vector<GUIKIT::File::Item>& items) -> GUIKIT::File::Item* {
    std::vector<Emulator::Interface::MediaGroup*> groups;
    for (auto* emulator : emulators)
        GUIKIT::Vector::combine(groups, emulator->getMediaGroups());

    return findSuitableItem(items, groups);
}

auto Fileloader::findSuitableItem(std::vector<GUIKIT::File::Item>& items, std::vector<Emulator::Interface::MediaGroup*>& groups) -> GUIKIT::File::Item* {
    std::vector<std::string> suffixList;

    for(auto* group : groups)
        GUIKIT::Vector::combine(suffixList, group->suffix);

    if (items.empty())
        return nullptr;

    for (auto& item : items) {
        if (item.isDirectory)
            continue;

        auto& info = item.info;

        if (!info.size || !info.exists)
            continue;

        std::string fileSuffix = GUIKIT::String::getExtension(info.name, "exe");
        GUIKIT::String::toLowerCase( fileSuffix );

        if (GUIKIT::Vector::find(suffixList, fileSuffix))
            return &item;
    }

    return nullptr;
}
