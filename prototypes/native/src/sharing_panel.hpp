#pragma once
inline void App::sharingPanel() {
    using namespace sharing;
    float width = 670, height = 520, x = floorf((W-width)/2), y = floorf((H-height)/2);
    float a = x+28, b = x+width-28, w = b-a, foot = y+height-65;
    fill(at(x,y,width,height),panel,14);
    outline(at(x,y,width,height),border,14);
    icon(Globe,a+11,y+36,22,purple);
    text(L"Monitoring & sync",a+35,y+15,w-100,41,23,white,600);
    if (!pairingNow) {
        icon(Close,b-10,y+36,18,body);
        hit(at(b-30,y+14,42,42),[this] { close(); });
    }
    auto tab = [&](Role role, float offset, const wchar_t *title, Icon glyph) {
        action(a+offset,y+73,197,title,glyph,[this,role] {
            if (selectedRole == role || pairingNow)
                return;
            selectedRole = role;
            problem.clear();
            invitation.clear();
            expires = 0;
            clearPasswords();
            const auto &config = pairingId && role == Role::Client ? remote().link : link;
            setInput(2,role == config.role ? config.address : L"");
            setInput(4,to_wstring(role == config.role ? config.port : defaultPort));
        },role == selectedRole ? 3 : 0);
    };
    tab(Role::Standalone,0,L"Local",Pulse);
    tab(Role::Server,208,L"Server",::Server);
    tab(Role::Client,416,L"Sync profile",Padlock);
    bool serve = selectedRole == Role::Server;
    if (selectedRole == Role::Standalone) {
        text(L"Monitor from this computer",a,y+149,w,36,20,white,600);
        text(L"Use your local profiles, SSH connection and schedules.",a,y+202,w,26,15,body);
        text(L"No COSMOS port is opened.",a,y+235,w,26,15,body);
        if (client())
            text(L"Your paired profiles stay saved. Background sync continues if enabled.",
                 a,y+305,w,30,14,gold);
    } else {
        text(serve ? L"Listen on IPv4 address" : L"COSMOS server",a,y+130,w-155,26,14,body,600);
        input(2,a,y+163,w-145,serve ? L"Local IPv4 address" : L"Hostname or IPv4 address");
        text(L"TCP port",b-130,y+130,130,26,14,body,600);
        input(4,b-130,y+163,130,L"47826");
        if (serve) {
            bool ready = server() && listener.listening();
            if (!ready) {
                text(L"Share the current local profile",a,y+231,w,32,19,white,600);
                text(L"Paired clients can read all its reports and request refreshes.",a,y+276,w,25,14,body);
                text(L"Only this computer can manage hosts or run SSH checks.",a,y+306,w,25,14,body);
                text(L"Use a LAN or VPN address. 0.0.0.0 listens on every IPv4 interface.",
                     a,y+350,w,28,14,gold);
                text(L"Start the server, then choose Pair device to connect a client.",a,y+387,w,26,14,muted);
            } else {
                action(b-155,y+220,155,invitation.empty() ? L"Pair device" : L"New code",Plus,[this] {
                    invitation = randomHex(12);
                    expires = invitation.empty() ? 0 : now()+300000;
                    if (!expires) problem = L"Unable to generate a pairing code.";
                },3,34);
                if (invitation.empty()) {
                    text(L"Listening   ·   " + link.address + L"   ·   " + to_wstring(link.port),
                         a,y+223,w-180,28,15,mint,600);
                    text(L"Clients see the selected profile and can request checks.",a,y+263,w,30,14,muted);
                } else {
                    auto seconds = expires > now() ? (expires-now()+999)/1000 : 0;
                    text(L"One-time pairing code   ·   " + to_wstring(seconds) + L"s left",a,y+223,w-180,28,15,mint,600);
                    auto code = listener.fingerprint().substr(0,32) + invitation;
                    for (size_t pos = 8; pos < code.size(); pos += 9)
                        code.insert(pos,L"-");
                    action(b-257,y+220,92,L"Copy",None,[this] {
                        if (invitation.empty() || now() >= expires)
                            return;
                        bool ok = copyInvitation && copyInvitation(listener.fingerprint().substr(0,32)+invitation);
                        toast(ok ? L"Pairing code copied" : L"Clipboard unavailable", !ok);
                    },0,34);
                    text(code,a,y+258,w,34,14,white,500,Start,true);
                }
                line(a,y+304,b,y+304,border);
                int count = int(link.devices.size());
                text(L"Paired devices   ·   " + to_wstring(count),a,y+311,w,29,14,muted,600);
                if (count) {
                    deviceIndex = std::clamp(deviceIndex,0,count-1);
                    auto it = std::next(link.devices.begin(),deviceIndex);
                    action(a,y+349,34,L"",Left,[this,count] { deviceIndex = (deviceIndex+count-1)%count; },0,32);
                    action(a+40,y+349,34,L"",Right,[this,count] { deviceIndex = (deviceIndex+1)%count; },0,32);
                    text(it->second + L"   ·   " + it->first.substr(0,8),a+90,y+346,w-225,38,15,white,600);
                    action(b-123,y+349,123,L"Revoke",Close,[this,hash=it->first] {
                        auto next = link;
                        next.devices.erase(hash);
                        if (changeLink(std::move(next))) toast(L"Device access revoked");
                    },2,32);
                } else
                    text(L"Select Pair device and enter the code on your other computer.",a,y+348,w,30,14,body);
            }
        } else {
            text(L"Profile name",a,y+222,290,25,14,body,600);
            input(3,a,y+252,296,L"Use server name");
            text(L"This device’s name",a+314,y+222,298,25,14,body,600);
            input(1,a+314,y+252,w-314,L"Desktop or laptop");
            text(L"One-time pairing code",a,y+313,w,25,14,body,600);
            input(10,a,y+345,w,pairingId ? L"Leave blank to reuse this pairing" : L"From Sync → Pair device on the server");
            text(live ? L"Reports stay in memory. Manage the servers on the other desktop."
                      : L"Connecting turns off Demo and selects this sync profile.",
                 a,y+392,w,26,14,live ? muted : gold);
        }
    }
    if (server() && selectedRole == Role::Client && problem.empty())
        text(L"Stop sharing under Local before selecting a sync profile.",a,foot-36,w,24,14,gold);
    else if (server() && !serve && problem.empty())
        text(L"Leaving Server disconnects all devices. They will need to pair again.",a,foot-36,w,24,14,gold);
    else if (!problem.empty())
        text(problem,a,foot-36,w,24,14,pink,600);
    if (pairingNow)
        text(L"Verifying server and pairing…",a,foot,w,38,15,purple,600,End);
    else {
        action(b-284,foot,108,L"Cancel",None,[this] { close(); });
        action(b-164,foot,164,serve ? (server() ? L"Apply" : L"Start server") :
               selectedRole == Role::Client ? L"Connect" : L"Use local",Check,[this] { saveSharing(); },1);
    }
}
