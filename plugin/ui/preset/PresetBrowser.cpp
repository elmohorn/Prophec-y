#include "PresetBrowser.h"
#include "p6/SysexCodec.h"

PresetBrowser::PresetBrowser(P6AudioProcessor& processor,juce::File root):processor_(processor),library_(std::move(root),P6AudioProcessor::factoryInitPreset())
{
    setLookAndFeel(&look_);
    look_.setColour(juce::TextButton::buttonColourId,juce::Colour{0xff353535});
    look_.setColour(juce::TextButton::textColourOffId,juce::Colour{0xffededeb});
    look_.setColour(juce::TextButton::buttonOnColourId,juce::Colour{0xff8d6234});
    look_.setColour(juce::ComboBox::outlineColourId,juce::Colour{0xff626262});
    look_.setColour(juce::ComboBox::arrowColourId,juce::Colour{0xffcba16c});
    look_.setColour(juce::PopupMenu::backgroundColourId,juce::Colour{0xff292929});
    look_.setColour(juce::PopupMenu::textColourId,juce::Colour{0xffededeb});
    look_.setColour(juce::PopupMenu::highlightedBackgroundColourId,juce::Colour{0xff72532f});
    look_.setColour(juce::PopupMenu::highlightedTextColourId,juce::Colours::white);
    look_.setColour(juce::ToggleButton::tickColourId,juce::Colour{0xffd5a46a});
    look_.setColour(juce::ScrollBar::thumbColourId,juce::Colour{0xff8a8a8a});
    setTitle("Preset browser");setOpaque(true);setFocusContainerType(juce::Component::FocusContainerType::keyboardFocusContainer);
    title_.setText("PRESETS / LOCAL LIBRARY",juce::dontSendNotification);title_.setFont(juce::Font(17.f).boldened());
    search_.setTextToShowWhenEmpty("Search name, category, bank or program",juce::Colour{0xffa2a2a2});search_.setTitle("Search presets");
    source_.addItemList(juce::StringArray{"All sources","Factory","Imported","User"},1);source_.setSelectedId(1);source_.setTitle("Preset source");
    bank_.setTitle("Preset bank");category_.setTitle("Preset category (Auto means inferred from name)");
    sort_.addItemList(juce::StringArray{"Order: Bank", "Order: Name", "Order: Source"},1);sort_.setSelectedId(1);sort_.setTitle("Sort presets");
    for(auto* component:std::array<juce::Component*,19>{&title_,&current_,&status_,&search_,&source_,&bank_,&category_,&sort_,&favorites_,&list_,&load_,&save_,&saveAs_,&favorite_,&import_,&exportProgram_,&exportBank_,&refresh_,&close_})addAndMakeVisible(component);
    // Load is the primary action; the remaining controls keep a neutral finish.
    load_.setColour(juce::TextButton::buttonColourId,juce::Colour{0xff674b30});
    load_.setColour(juce::TextButton::textColourOffId,juce::Colour{0xffffead0});
    for(auto* label:{&title_,&current_,&status_})label->setColour(juce::Label::textColourId,juce::Colour{0xffdededc});
    current_.setColour(juce::Label::textColourId,juce::Colour{0xffbdbdbb});
    status_.setColour(juce::Label::textColourId,juce::Colour{0xffaaaaa8});
    for(auto* box:{&source_,&bank_,&category_,&sort_}){box->setColour(juce::ComboBox::backgroundColourId,juce::Colour{0xff313131});box->setColour(juce::ComboBox::textColourId,juce::Colour{0xffededeb});}
    search_.setColour(juce::TextEditor::backgroundColourId,juce::Colour{0xff202020});search_.setColour(juce::TextEditor::textColourId,juce::Colour{0xffededeb});
    search_.setColour(juce::TextEditor::outlineColourId,juce::Colour{0xff626262});
    search_.setColour(juce::TextEditor::focusedOutlineColourId,juce::Colour{0xffc6965e});
    search_.setColour(juce::CaretComponent::caretColourId,juce::Colour{0xffe5b67c});
    favorites_.setColour(juce::ToggleButton::textColourId,juce::Colour{0xffdededc});
    list_.setColour(juce::ListBox::backgroundColourId,juce::Colour{0xff202020});list_.setColour(juce::ListBox::outlineColourId,juce::Colour{0xff555555});list_.setRowHeight(34);list_.setOutlineThickness(1);
    search_.onTextChange=[this]{rebuildRows();};source_.onChange=[this]{rebuildRows();};bank_.onChange=[this]{rebuildRows();};category_.onChange=[this]{rebuildRows();};sort_.onChange=[this]{rebuildRows();};favorites_.onClick=[this]{rebuildRows();};
    load_.onClick=[this]{loadSelected();};save_.onClick=[this]{save(false);};saveAs_.onClick=[this]{save(true);};
    favorite_.onClick=[this]{if(const auto* p=selected()){const auto id=p->id;const auto value=!p->favorite;report(library_.setFavorite(id,value),"Favorite updated");rebuildRows();}};
    import_.onClick=[this]{importFile();};exportProgram_.onClick=[this]{exportFile(false);};exportBank_.onClick=[this]{exportFile(true);};refresh_.onClick=[this]{refreshLibrary();};close_.onClick=[this]{if(onClose)onClose();};
    load_.setTooltip("Load the selected preset. Unsaved edits require confirmation.");
    save_.setTooltip("Overwrite the active User preset; Factory/Imported use Save As.");
    exportProgram_.setTooltip("Export the CURRENT Prophet patch, including current edits; Character and globals are not SysEx.");
    exportBank_.setTooltip("Export SAVED entries in the selected bank as concatenated SysEx dumps. Current unsaved edits are not included.");
    refreshLibrary();
}
void PresetBrowser::paint(juce::Graphics& g)
{
    // Fully opaque continuation of the top glass, with no seam at its top.
    g.fillAll(juce::Colour{0xff151718});
    // The same opaque smoked glass as the header; the thin metal sides and
    // bottom rim continue its outline without a horizontal join at the top.
    g.setGradientFill(juce::ColourGradient(juce::Colour{0xff151718},0.f,0.f,juce::Colour{0xff0f1011},0.f,static_cast<float>(getHeight()),false));g.fillRect(getLocalBounds());
    g.setColour(juce::Colour{0xff555555});
    g.drawVerticalLine(0,0.f,static_cast<float>(getHeight()-5));g.drawVerticalLine(getWidth()-1,0.f,static_cast<float>(getHeight()-5));
    g.drawHorizontalLine(getHeight()-1,5.f,static_cast<float>(getWidth()-5));
    g.drawLine(0.f,static_cast<float>(getHeight()-5),5.f,static_cast<float>(getHeight()-1));
    g.drawLine(static_cast<float>(getWidth()-1),static_cast<float>(getHeight()-5),static_cast<float>(getWidth()-5),static_cast<float>(getHeight()-1));
    g.setColour(juce::Colour{0xff343434});g.drawHorizontalLine(getHeight()-4,6.f,static_cast<float>(getWidth()-6));
    // Fine inside edge gives the dark glass depth without showing the panel
    // underneath; keep the top open where it joins the header.
    g.setColour(juce::Colours::white.withAlpha(.075f));
    g.drawVerticalLine(4,0.f,static_cast<float>(getHeight()-9));
    g.drawVerticalLine(getWidth()-5,0.f,static_cast<float>(getHeight()-9));
    g.setColour(juce::Colour{0xff555555});g.drawHorizontalLine(65,18.f,static_cast<float>(getWidth()-18));
    g.setFont(10.f);g.setColour(juce::Colour{0xffc6aa87});const int columns=getWidth()-36;
    g.drawText("NAME",26,112,columns*36/100-12,18,juce::Justification::centredLeft);
    g.drawText("SOURCE / BANK",18+columns*36/100,112,columns*36/100,18,juce::Justification::centredLeft);
    g.drawText("PROGRAM",18+columns*72/100,112,columns*9/100,18,juce::Justification::centredLeft);
    g.drawText("CATEGORY (AUTO = INFERRED)",18+columns*82/100,112,columns*18/100-8,18,juce::Justification::centredLeft);
    // Visual breathing room separates playing/saving from file operations.
    g.setColour(juce::Colour{0xff535353});
    const float y=static_cast<float>(getHeight()-70);
    g.drawVerticalLine(18+4*113+2,y+3.f,y+23.f);
    g.drawVerticalLine(18+4*113+20+3*113+40+20+2,y+3.f,y+23.f);
}
void PresetBrowser::resized()
{
    const int width=getWidth();title_.setBounds(18,10,330,26);close_.setBounds(width-105,12,85,24);
    current_.setBounds(18,39,width-36,22);search_.setBounds(18,72,width-775,28);source_.setBounds(width-745,72,125,28);bank_.setBounds(width-610,72,155,28);category_.setBounds(width-445,72,130,28);sort_.setBounds(width-305,72,125,28);favorites_.setBounds(width-170,72,152,28);
    // Size the viewport to whole rows. Otherwise scrolling to the final
    // selected preset leaves a cropped row at the top of the list.
    const int listAvailable=std::max(0,getHeight()-70-8-132);
    const int listHeight=2+std::max(0,(listAvailable-2)/34)*34;
    list_.setBounds(18,132,width-36,listHeight);
    const int y=getHeight()-70;int x=18;
    for(auto* button:{&load_,&save_,&saveAs_,&favorite_,&import_,&exportProgram_,&exportBank_,&refresh_}){const int w=button==&exportProgram_?145:button==&exportBank_?125:105;button->setBounds(x,y,w,26);x+=w+8;if(button==&favorite_||button==&exportBank_)x+=20;}
    status_.setBounds(18,getHeight()-37,width-36,25);
}
void PresetBrowser::report(juce::Result result,const juce::String& success){status_.setText(result.wasOk()?success:result.getErrorMessage(),juce::dontSendNotification);}
bool PresetBrowser::refreshCurrent()
{
    const bool dirty=processor_.presetDirty();current_.setText("CURRENT: "+processor_.activePresetName()+(dirty?" *   / UNSAVED":"   / saved baseline"),juce::dontSendNotification);return dirty;
}
void PresetBrowser::refreshLibrary()
{
    const auto result=library_.scan();const auto oldBank=bank_.getText(),oldCategory=category_.getText();banks_.clear();bank_.clear(juce::dontSendNotification);category_.clear(juce::dontSendNotification);
    bank_.addItem("All banks",1);category_.addItem("All categories",1);juce::StringArray categories;
    for(const auto& p:library_.entries()) {
        if(std::find(banks_.begin(),banks_.end(),p.bankKey)==banks_.end()){banks_.push_back(p.bankKey);bank_.addItem(p.bankLabel,static_cast<int>(banks_.size())+1);}
        if(p.category.isNotEmpty())categories.addIfNotAlreadyThere(p.category);
    }
    categories.sortNatural();category_.addItemList(categories,2);bank_.setSelectedId(1,juce::dontSendNotification);category_.setSelectedId(1,juce::dontSendNotification);
    for(int i=0;i<bank_.getNumItems();++i)if(bank_.getItemText(i)==oldBank)bank_.setSelectedId(bank_.getItemId(i),juce::dontSendNotification);
    for(int i=0;i<category_.getNumItems();++i)if(category_.getItemText(i)==oldCategory)category_.setSelectedId(category_.getItemId(i),juce::dontSendNotification);
    rebuildRows();refreshCurrent();report(result,"Factory includes Sequential Factory and Old Men of MIDI. Import .syx programs or save User presets.");
}
void PresetBrowser::rebuildRows()
{
    const auto* old=selected();const auto oldId=old?old->id:juce::String{};rows_.clear();const auto query=search_.getText().trim();std::vector<const p6plugin::PresetEntry*> matches;
    for(const auto& p:library_.entries()) {
        const int source=p.source==p6plugin::PresetSource::Factory?2:p.source==p6plugin::PresetSource::Imported?3:4;
        if(source_.getSelectedId()>1&&source_.getSelectedId()!=source)continue;
        if(favorites_.getToggleState()&&!p.favorite)continue;
        const int bankIndex=bank_.getSelectedId()-2;if(bankIndex>=0&&bankIndex<static_cast<int>(banks_.size())&&p.bankKey!=banks_[static_cast<std::size_t>(bankIndex)])continue;
        if(category_.getSelectedId()>1&&p.category!=category_.getText())continue;
        const auto haystack=p.name+" "+p.category+" "+p.bankLabel+" "+(p.program>=0?juce::String(p.bank*100+p.program).paddedLeft('0',3):juce::String{});
        if(query.isNotEmpty()&&!haystack.containsIgnoreCase(query))continue;matches.push_back(&p);
    }
    if(sort_.getSelectedId()>1)std::stable_sort(matches.begin(),matches.end(),[this](const auto* a,const auto* b){
        if(sort_.getSelectedId()==3&&a->source!=b->source)return static_cast<int>(a->source)<static_cast<int>(b->source);
        const int name=a->name.compareNatural(b->name);if(name!=0)return name<0;
        if(a->bankLabel!=b->bankLabel)return a->bankLabel.compareNatural(b->bankLabel)<0;
        return a->program<b->program;
    });
    for(const auto* p:matches)rows_.push_back(p->id);
    title_.setText("PRESETS / LOCAL LIBRARY  ("+juce::String(rows_.size())+")",juce::dontSendNotification);
    list_.deselectAllRows();list_.updateContent();for(std::size_t i=0;i<rows_.size();++i)if(rows_[i]==oldId)list_.selectRow(static_cast<int>(i));
    if(list_.getSelectedRow()<0)
        if(const auto* active=library_.find(processor_.activePresetId());
           active && processor_.matchesPreset(active->id,active->state))
            for(std::size_t i=0;i<rows_.size();++i)
                if(rows_[i]==active->id)list_.selectRow(static_cast<int>(i));
    selectedRowsChanged(list_.getSelectedRow());list_.repaint();
}
const p6plugin::PresetEntry* PresetBrowser::selected() const {const int row=list_.getSelectedRow();return row>=0&&row<static_cast<int>(rows_.size())?library_.find(rows_[static_cast<std::size_t>(row)]):nullptr;}
void PresetBrowser::selectedRowsChanged(int){const auto* p=selected();
    juce::String tip="Load the selected preset. Unsaved edits require confirmation.";
    if(p && p->state.presetAttenuation)
        tip+=" Post-FX preset trim "+juce::String(-0.1*p->state.presetAttenuation,1)+" dB.";
    load_.setTooltip(tip);
    load_.setEnabled(p!=nullptr);favorite_.setEnabled(p!=nullptr);favorite_.setButtonText(p&&p->favorite?"UNFAVORITE":"FAVORITE");exportBank_.setEnabled(p!=nullptr);}
void PresetBrowser::paintListBoxItem(int row,juce::Graphics& g,int width,int height,bool selectedRow)
{
    if(row<0||row>=static_cast<int>(rows_.size()))return;const auto* p=library_.find(rows_[static_cast<std::size_t>(row)]);if(!p)return;
    g.fillAll(juce::Colour{selectedRow?0xff534331:row%2?0xff2a2a2a:0xff242424});
    if(selectedRow){g.setColour(juce::Colour{0xffd5a46a});g.fillRect(0,0,3,height);}
    g.setFont(juce::Font(14.f).boldened());g.setColour(juce::Colour{0xfff3f3f0});
    g.drawText((p->favorite?juce::String::fromUTF8("\xe2\x98\x85 "):juce::String("  "))+p->name,8,0,width*36/100-12,height,juce::Justification::centredLeft);
    g.setFont(13.f);g.setColour(juce::Colour{0xffb0b0ae});g.drawText(p->bankLabel,width*36/100,0,width*36/100-8,height,juce::Justification::centredLeft);
    g.drawText(p->program>=0?juce::String(p->bank*100+p->program).paddedLeft('0',3):"--",width*72/100,0,width*9/100,height,juce::Justification::centredLeft);
    g.setColour(p->category.startsWith("Auto /")?juce::Colour{0xffd8b68c}:juce::Colour{0xffb0b0ae});
    g.drawText(p->category,width*82/100,0,width*18/100-8,height,juce::Justification::centredLeft);
}
void PresetBrowser::guardReplace(std::function<void()> action)
{
    if(!processor_.presetDirty()){action();return;}
    const juce::Component::SafePointer<PresetBrowser> safe(this);
    juce::AlertWindow::showAsync(juce::MessageBoxOptions{}.withIconType(juce::MessageBoxIconType::WarningIcon).withTitle("Unsaved preset edits").withMessage("The current patch has unsaved edits. Cancel to save them first, or discard them and load the selected preset.").withButton("Discard and load").withButton("Cancel"),[safe,action=std::move(action)](int result){if(safe&&result==1)action();});
}
void PresetBrowser::loadSelected()
{
    const auto* found=selected();if(!found)return;const auto entry=*found;const juce::Component::SafePointer<PresetBrowser> safe(this);
    guardReplace([safe,entry]{if(!safe)return;safe->processor_.loadMusicalPreset(entry.state,entry.id,entry.name);safe->refreshCurrent();safe->status_.setText("Loaded "+entry.name+" / globals retained",juce::dontSendNotification);});
}
void PresetBrowser::save(bool asNew)
{
    const auto* active=library_.find(processor_.activePresetId());
    if(asNew||!active||active->source!=p6plugin::PresetSource::User||!processor_.matchesPreset(active->id,active->state)){saveAsDialog();return;}
    const auto id=active->id,name=active->name;juce::String saved;
    const auto snapshot=processor_.presetSnapshot();const auto result=library_.saveUser(id,snapshot,name,active->category,active->bank,active->program,saved);
    if(result.wasOk())processor_.adoptPreset(saved,name,&snapshot);report(result,"Saved "+name);rebuildRows();refreshCurrent();
}
void PresetBrowser::saveAsDialog()
{
    auto* dialog=new juce::AlertWindow("Save User preset","Name/category are library metadata; the original Prophet payload/name stays intact.",juce::MessageBoxIconType::NoIcon);
    int program=0;for(;program<100;++program){bool occupied=false;for(const auto& p:library_.entries())if(p.source==p6plugin::PresetSource::User&&p.bank==0&&p.program==program)occupied=true;if(!occupied)break;}
    dialog->addTextEditor("name",processor_.activePresetName(),"Name");dialog->addTextEditor("category",{},"Category");dialog->addTextEditor("bank","0","User bank (0-9)");dialog->addTextEditor("program",juce::String(std::min(program,99)),"Program (0-99)");
    dialog->addButton("Save",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
    const juce::Component::SafePointer<PresetBrowser> safe(this);const juce::Component::SafePointer<juce::AlertWindow> window(dialog);
    dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,window](int result){if(!safe||!window||result!=1)return;
        const auto name=window->getTextEditorContents("name"),category=window->getTextEditorContents("category"),bank=window->getTextEditorContents("bank").trim(),programText=window->getTextEditorContents("program").trim();
        if(bank.isEmpty()||programText.isEmpty()||!bank.containsOnly("0123456789")||!programText.containsOnly("0123456789")){safe->report(juce::Result::fail("Bank/program must be whole numbers"),{});return;}
        const auto snapshot=safe->processor_.presetSnapshot();juce::String saved;const auto savedResult=safe->library_.saveUser({},snapshot,name,category,bank.getIntValue(),programText.getIntValue(),saved);
        if(savedResult.wasOk())safe->processor_.adoptPreset(saved,name.trim(),&snapshot);safe->refreshLibrary();safe->report(savedResult,"Saved "+name);
    }),true);
}
void PresetBrowser::importFile()
{
    chooser_=std::make_unique<juce::FileChooser>("Import Prophet-6 program or bank",juce::File{},"*.syx");const juce::Component::SafePointer<PresetBrowser> safe(this);
    chooser_->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& chooser){if(!safe||safe->closing_)return;const auto file=chooser.getResult();if(!file.existsAsFile())return;
        if(file.getSize()>16*1024*1024){safe->report(juce::Result::fail("SysEx file exceeds 16 MiB"),{});return;}
        juce::MemoryBlock bytes;if(!file.loadFileAsData(bytes)){safe->report(juce::Result::fail("Could not read SysEx file"),{});return;}
        int count=0;const auto result=safe->library_.importSysex({static_cast<const std::uint8_t*>(bytes.getData()),bytes.getSize()},file.getFileNameWithoutExtension(),count);safe->refreshLibrary();safe->report(result,"Imported "+juce::String(count)+" program(s); current sound retained");
    });
}
void PresetBrowser::exportFile(bool bank)
{
    std::vector<std::uint8_t> bytes;juce::String title;
    if(bank){const auto* p=selected();if(!p)return;bytes=library_.exportBank(p->bankKey);title="Export "+p->bankLabel+" (saved entries; current edits excluded)";}
    else {
        const auto state=processor_.presetSnapshot();const auto* active=library_.find(processor_.activePresetId());
        if(active&&!processor_.matchesPreset(active->id,active->state))active=nullptr;
        if(active&&active->state.patch.rawPayload==state.patch.rawPayload)bytes=p6plugin::PresetLibrary::exportProgram(*active);
        else {p6plugin::PresetEntry current;current.state=state;current.bank=active?active->bank:state.patch.bank;current.program=active?active->program:state.patch.program;bytes=p6plugin::PresetLibrary::exportProgram(current);}title="Export current Prophet program (.syx)";
    }
    if(bytes.empty()){report(juce::Result::fail("No programs to export"),{});return;}
    chooser_=std::make_unique<juce::FileChooser>(title,juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(bank?"prophec-y-bank.syx":"prophec-y-program.syx"),"*.syx");const juce::Component::SafePointer<PresetBrowser> safe(this);
    chooser_->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,[safe,bytes=std::move(bytes)](const juce::FileChooser& chooser){if(!safe||safe->closing_)return;auto file=chooser.getResult();if(file==juce::File{})return;juce::TemporaryFile temp(file);
        const bool ok=temp.getFile().replaceWithData(bytes.data(),bytes.size())&&temp.overwriteTargetFileWithTemporary();safe->report(ok?juce::Result::ok():juce::Result::fail("Could not export SysEx file"),"Exported "+file.getFileName());
    });
}

