#pragma once

// Local IDs are positive. Negative picker IDs refer to saved connections,
// never to the profile ID supplied by a COSMOS server.
inline void App::chooseProfile(int id) {
    if (pairingNow || !id) return;
    if (id == (client() ? -remotes.selected : profiles.current.id)) {
        close();
        return;
    }
    if (id < 0) {
        if (!remotes.items.contains(-id))
            return;
        if (server() || !live) {
            toast(server() ? L"Stop sharing in Settings before viewing a sync profile."
                           : L"Turn off Demo in Settings to connect.", true);
            return;
        }
        remotes.selected = -id;
    } else {
        if (id != profiles.current.id && !profiles.select(id, real))
            return;
        remotes.selected = 0;
    }
    reconcileProfiles();
    notifyUntil = 0;
    persist();
    tray.sync(traySummary());
    go(page == Security ? Security : Dashboard);
    if (!live)
        toast(L"Profile selected. Turn off Demo in Settings to connect.");
}

inline void App::toggleBackground(int id) {
    if (id < 0) {
        auto it = remotes.items.find(-id);
        if (it == remotes.items.end()) return;
        it->second.background = !it->second.background;
    } else {
        auto *label = profiles.label(id);
        if (!label) return;
        label->background = !label->background;
    }
    reconcileProfiles();
    persist();
    tray.sync(traySummary());
}

inline void App::saveProfile() {
    auto name = trim(inputs[1].value);
    if (profileId < 0) {
        if (!remotes.items.contains(-profileId) || !remotes.available(profiles,name,-profileId)) {
            problem = L"Use a unique name of 1–32 characters. Demo is reserved.";
            return;
        }
        remotes.items.at(-profileId).name = name;
        persist();
        setOverlay(Workspace);
        return;
    }
    if (!profiles.available(name, profileId) ||
        std::any_of(remotes.items.begin(), remotes.items.end(), [&](const auto &p) {
            return lower(p.second.name) == lower(name);
        })) {
        problem = L"Use a unique name of 1–32 characters. Demo is reserved.";
        return;
    }
    if (profileId) {
        if (auto *label = profiles.label(profileId))
            label->name = name;
        persist();
        setOverlay(Workspace);
    } else {
        if (profiles.others.size() >= profile::Profiles::limit - 1 || profiles.next >= profile::maxId) {
            problem = L"Profile limit reached.";
            return;
        }
        int id = profiles.next++;
        profiles.others.push_back({{id, name, false}, {}});
        chooseProfile(id);
    }
}

inline void App::removeProfile(int id) {
    if (id < 0) {
        if (-id == remotes.selected || !remotes.items.erase(-id)) return;
        retireSession(-id);
    } else {
        if (!profiles.label(id)) return;
        if (id == profiles.current.id) {
            if (!client() || profiles.others.empty()) return;
            profiles.select(profiles.others.front().label.id,real);
        }
        if (jobProfile == id)
            abandon();
        std::erase_if(profiles.others, [id](const auto &p) { return p.label.id == id; });
    }
    persist();
    tray.sync(traySummary());
    setOverlay(Workspace);
}

inline void App::profilePanel() {
    using namespace security;
    bool list = overlay == Workspace, remove = overlay == RemoveProfile;
    auto profileName = [this](int id) -> const wstring & {
        return id < 0 ? remotes.items.at(-id).name : profiles.label(id)->name;
    };
    int count = int(profiles.others.size() + remotes.items.size()) + 1, capacity = min(count, 6);
    float width = list ? 664.f : 490.f, height = list ? 219.f + 70 * capacity : 264.f;
    float x = floorf((W - width) / 2), y = floorf((H - height) / 2), a = x + 27;
    float right = x + width - 27, bottom = y + height;
    card(*this, at(x, y, width, height));
    icon(Layers, a + 12, y + 38, 23, purple);
    text(list ? L"Server profiles" : remove ? L"Remove profile?" : profileId ? L"Rename profile" : L"New profile",
         a + 36, y + 17, width - 124, 40, 23, white, 600);
    auto back = [this, list] {
        if (list) close();
        else setOverlay(Workspace);
    };
    icon(Close, right - 9, y + 38, 18, body);
    hit(at(right - 30, y + 16, 43, 42), back);
    if (!list) {
        if (remove) {
            text(profileName(profileId), a, y + 67, width - 54, 32, 17, white, 600);
            text(profileId < 0 ? L"Forget this pairing on this device? The server stays unchanged."
                               : L"Remove this profile, its servers and saved checks from COSMOS?",
                 a, y + 110, width - 54, 28, 14, body);
            text(profileId < 0 ? L"You will need a new code to pair again." : L"This cannot be undone.", a, y + 141, width - 54, 24, 14, gold);
        } else {
            text(L"Profile name", a, y + 70, width - 54, 24, 14, body, 600);
            input(1, a, y + 102, width - 54, L"Personal or Work");
            text(!problem.empty() ? problem : profileId ? L"Your servers and saved checks stay with this profile."
                 : L"The new profile starts empty and becomes the selected profile.",
                 a, y + 151, width - 54, 24, 13, problem.empty() ? muted : pink);
        }
        action(right - 270, bottom - 63, 103, L"Cancel", None, back);
        action(right - 156, bottom - 63, 156, remove ? L"Remove" : profileId ? L"Save name" : L"Create profile",
               remove ? Trash : Check, [this, remove] {
                   if (remove) removeProfile(profileId);
                   else saveProfile();
               }, remove ? 2 : 1);
        return;
    }
    text(live ? L"Select a profile to monitor. Enable background checks to keep others running."
              : L"Demo is on. Turn it off in Settings to start monitoring your profiles.",
         a, y + 62, width - 54, 23, 14, live ? muted : gold);
    text(L"PROFILE", a + 14, y + 99, 140, 23, 12, muted, 600);
    text(L"BACKGROUND", right - 232, y + 99, 128, 23, 12, muted, 600, Center);
    auto editName = [this, profileName](int id) {
        profileId = id;
        setOverlay(ProfileForm);
        setInput(1, id ? profileName(id) : L"");
        if (!capture)
            edit(1);
    };
    int selectedId = client() ? -remotes.selected : profiles.current.id;
    vector<int> ids{profiles.current.id};
    for (auto &p : profiles.others)
        ids.push_back(p.label.id);
    std::sort(ids.begin(), ids.end());
    for (const auto &[id, entry] : remotes.items)
        ids.push_back(-id);
    auto chosen = std::find(ids.begin(), ids.end(), selectedId);
    std::rotate(ids.begin(), chosen, chosen + 1);
    detailLimit = count - capacity;
    detailScroll = std::clamp(detailScroll, 0, detailLimit);
    for (int i = 0; i < capacity; ++i) {
        int id = ids[i + detailScroll];
        bool synced = id < 0, active = id == selectedId;
        bool background = synced ? remotes.items.at(-id).background : profiles.label(id)->background;
        float m = y + 162 + i * 70;
        auto row = at(a, m - 31, width - 54, 62), choose = at(a, m - 31, width - 294, 62);
        fill(row, active ? 0x28243f : hot(choose) ? hover : 0x191d2d, 9);
        if (active)
            outline(row, 0x514678, 9);
        icon(synced ? Globe : active ? CheckCircle : Server, a + 26, m, 19, active ? purple : muted);
        text(profileName(id), a + 49, m - 24, 312, 25, 16, active ? purple : white, 600);
        wstring description;
        if (synced) {
            const auto &r = remotes.items.at(-id);
            description = L"Sync   ·   " + r.link.address;
            if (remoteMonitored(-id)) {
                auto &state = sessions.at(-id);
                description += state.linked ? L"   ·   Connected" : state.lastSync ? L"   ·   Offline" : L"   ·   Waiting";
            }
        } else {
            size_t n = profiles.find(id, real)->hosts.size();
            description = L"Local   ·   " + to_wstring(n) + (n == 1 ? L" server" : L" servers");
            if (active) description += L"   ·   Selected";
            else if (background && live) description += L"   ·   Monitoring";
        }
        text(description, a + 49, m + 1, 300, 22, 13, muted);
        hit(choose, [this, id] { chooseProfile(id); });
        fill(at(right - 189, m - 11, 42, 22), background ? purple : 0x393e53, 11);
        circle(right - (background ? 158 : 178), m, 8, background ? 0x241b45 : white);
        hit(at(right - 210, m - 24, 84, 48), [this, id] { toggleBackground(id); });
        action(right - 100, m - 18, 36, L"", Edit, [id, editName] { editName(id); }, 0, 36);
        if (!active && (synced || !profiles.others.empty()))
            action(right - 52, m - 18, 36, L"", Trash, [this, id] {
                profileId = id;
                setOverlay(RemoveProfile);
            }, 0, 36);
    }
    if (detailLimit)
        fill(at(right + 12, y + 130 + 70.f * capacity * detailScroll / count, 4,
                70.f * capacity * capacity / count), 0x535972, 2);
    line(a, bottom - 80, right, bottom - 80, border);
    text(L"Switch profiles to remove the selected one.", a, bottom - 60, 300, 36, 13, muted);
    action(right - 293, bottom - 61, 137, L"Add sync", Globe, [this] { beginSharing(true); });
    action(right - 146, bottom - 61, 146, L"New local", Plus, [editName] { editName(0); }, 1);
}
