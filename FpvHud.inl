namespace
{
    const int FpCardWidth = 244;
    const int FpCardHeight = 79;

    struct FpCard
    {
        MyGUI::Widget* panel;
        MyGUI::ImageBox* portrait;
        MyGUI::TextBox* name;
        MyGUI::TextBox* faction;
        MyGUI::Widget* fill[2];
        MyGUI::TextBox* value[2];
        hand owner;
    };

    MyGUI::TextBox* fpCardText(MyGUI::Widget* parent, int x, int y, int w, int h)
    {
        MyGUI::TextBox* box = parent->createWidget<MyGUI::TextBox>(
            "Kenshi_TextboxStandardText_Small", x, y, w, h, MyGUI::Align::Default);
        box->setNeedMouseFocus(false);
        return box;
    }

    FpCard fpCreateCard(MyGUI::Widget* root)
    {
        FpCard card = {};
        card.panel = root->createWidget<MyGUI::Widget>("Kenshi_TimeMoneyPanelSkin",
            14, 14, FpCardWidth, FpCardHeight, MyGUI::Align::Default);
        card.panel->setNeedMouseFocus(false);
        card.portrait = card.panel->createWidget<MyGUI::ImageBox>("ImageBox",
            9, 10, 56, 56, MyGUI::Align::Default);
        card.portrait->setNeedMouseFocus(false);
        card.name = fpCardText(card.panel, 74, 5, 159, 18);
        card.faction = fpCardText(card.panel, 74, 21, 159, 15);
        card.faction->setTextColour(MyGUI::Colour(0.75f, 0.68f, 0.53f));
        for (int i = 0; i < 2; ++i)
        {
            const int y = 39 + i * 15;
            MyGUI::Widget* track = card.panel->createWidget<MyGUI::Widget>("Kenshi_LifeBarStunnedSkin",
                74, y, 156, 14, MyGUI::Align::Default);
            track->setNeedMouseFocus(false);
            card.fill[i] = track->createWidget<MyGUI::Widget>(
                i == 0 ? "Kenshi_LifeBarHurtSkin" : "Kenshi_LifeBarHealedSkin",
                0, 0, 156, 14, MyGUI::Align::Default);
            card.fill[i]->setNeedMouseFocus(false);
            card.value[i] = fpCardText(card.panel, 74, y - 1, 156, 15);
            card.value[i]->setTextAlign(MyGUI::Align::Center);
            card.value[i]->setTextColour(MyGUI::Colour::White);
            card.value[i]->setTextShadow(true);
            card.value[i]->setTextShadowColour(MyGUI::Colour::Black);
        }
        return card;
    }

    void fpRenderCard(FpCard& card, Character* character, int index)
    {
        card.panel->setVisible(true);
        card.panel->setPosition(14, 14 + index * (FpCardHeight + 4));
        card.name->setCaption(character->getName());
        card.name->setTextColour(index == 0 ? MyGUI::Colour(1.0f, 0.85f, 0.56f) : MyGUI::Colour::White);
        Faction* faction = character->getFaction();
        card.faction->setCaption(faction ? faction->getName() : std::string());
        PortraitManager* portraits = PortraitManager::getInstance();
        if (portraits)
        {
            const hand& owner = character->getHandle();
            portraits->setImageWidget(owner, card.portrait, !(owner == card.owner));
            card.owner = owner;
        }
        MedicalSystem* medical = character->getMedical();
        const float nutrition = medical ? std::max(0.0f, std::min(300.0f, 300.0f - medical->hunger)) : 0.0f;
        const float current[] = { medical ? medical->blood : 0.0f, nutrition };
        const float maximum[] = { medical ? medical->getMaxBlood() : 0.0f, 300.0f };
        const wchar_t* labels[] = { L"\u041a\u0440\u043e\u0432\u044c", L"\u0413\u043e\u043b\u043e\u0434" };
        for (int i = 0; i < 2; ++i)
        {
            const float ratio = maximum[i] > 0.0f ? current[i] / maximum[i] : 0.0f;
            const int width = int(std::max(0.0f, std::min(1.0f, ratio)) * 156.0f);
            card.fill[i]->setSize(width, 14);
            card.fill[i]->setVisible(medical && width > 0);
            wchar_t caption[64];
            if (medical)
                swprintf_s(caption, 64, L"%ls  %.0f / %.0f", labels[i], current[i], maximum[i]);
            else
                swprintf_s(caption, 64, L"%ls  \u2014", labels[i]);
            card.value[i]->setCaption(caption);
        }
    }

    MyGUI::Widget* fpFindPanel(MyGUI::Widget* root, const std::string& suffix)
    {
        for (size_t i = 0; i < root->getChildCount(); ++i)
        {
            MyGUI::Widget* widget = root->getChildAt(i);
            const std::string& name = widget->getName();
            if (name.size() >= suffix.size()
                && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0)
                return widget;
        }
        return nullptr;
    }
}

static void fpUpdateHudLayout()
{
    MainBarGUI* bar = gui ? gui->mainbar : nullptr;
    MyGUI::Widget* squad = bar ? bar->portraitsTabPanel : nullptr;
    MyGUI::Widget* root = squad ? squad->getParent() : nullptr;
    static MyGUI::Widget* previousRoot = nullptr;
    static std::vector<FpCard> cards;
    static bool compact = false;
    static MyGUI::IntPoint clockPosition;
    static bool squadVisible, medicalVisible, informationVisible, extendVisible;
    if (root != previousRoot)
    {
        previousRoot = root;
        cards.clear();
        compact = false;
    }
    if (!root || !bar->timeText) return;

    MyGUI::Widget* clock = bar->timeText->getParent();
    MyGUI::Widget* medical = fpFindPanel(root, "MedicalPanel");
    MyGUI::Widget* information = fpFindPanel(root, "InformationPanel");
    if (!clock) return;

    const bool fpMode = (s_firstPersonActive || s_fpSuspendedForInv)
        && s_mode == MODE_FREE_MOVE && !s_loadGuardActive;
    if (!fpMode)
    {
        if (!compact) return;
        squad->setVisible(squadVisible);
        if (medical) medical->setVisible(medicalVisible);
        if (information) information->setVisible(informationVisible);
        if (bar->extendInfoPanelButton) bar->extendInfoPanelButton->setVisible(extendVisible);
        clock->setPosition(clockPosition);
        compact = false;
        for (size_t i = 0; i < cards.size(); ++i) cards[i].panel->setVisible(false);
        return;
    }
    if (!compact)
    {
        squadVisible = squad->getVisible();
        medicalVisible = medical && medical->getVisible();
        informationVisible = information && information->getVisible();
        extendVisible = bar->extendInfoPanelButton && bar->extendInfoPanelButton->getVisible();
        clockPosition = clock->getPosition();
        compact = true;
    }

    const bool inventory = isOwnInventoryOpen();
    squad->setVisible(false);
    if (medical) medical->setVisible(inventory && medicalVisible);
    if (information) information->setVisible(inventory && informationVisible);
    if (bar->extendInfoPanelButton) bar->extendInfoPanelButton->setVisible(inventory && extendVisible);

    const MyGUI::IntSize view = MyGUI::RenderManager::getInstance().getViewSize();
    clock->setPosition(std::max(0, view.width - clock->getWidth() - 14), 14);
    std::vector<Character*> roster;
    if (s_firstPersonActive && !inventory && s_freeMoveAnchor && !dcUiWantsCursor())
    {
        Character* anchor = s_freeMoveAnchor;
        roster.push_back(anchor);
        ActivePlatoon* platoon = anchor->getPlatoon();
        const lektor<Character*>& players = ou->player->getAllPlayerCharacters();
        const int capacity = std::max(1, (view.height - 100) / (FpCardHeight + 4));
        for (auto it = players.begin(); it != players.end() && int(roster.size()) < capacity; ++it)
            if (*it && *it != anchor && platoon && (*it)->getPlatoon() == platoon)
                roster.push_back(*it);
    }
    for (size_t i = 0; i < roster.size(); ++i)
    {
        if (i == cards.size()) cards.push_back(fpCreateCard(root));
        fpRenderCard(cards[i], roster[i], int(i));
    }
    for (size_t i = roster.size(); i < cards.size(); ++i) cards[i].panel->setVisible(false);
}
