/* This file is part of RetroFE.
 *
 * RetroFE is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * RetroFE is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with RetroFE.  If not, see <http://www.gnu.org/licenses/>.
 */
#pragma once

#include "Navigator.h"
#include <map>
#include <optional>
#include <string>

namespace Manager
{
    // Where RetroFE goes after an action closed Manage (ManagerUI keeps one,
    // static, since RetroFE reloads by starting again; RetroFE polls it).
    // Kept free of SDL so the rules are tested:
    //
    //   reopen()    Once RetroFE is back up, open the saved stack and message
    //   reloading() the reload is starting: it's kept for the RetroFE
    //               that comes back up
    //   shutdown()  RetroFE is going away: dropped unless reloading()
    class AfterReload
    {
    public:
        struct Screen
        {
            std::string form;
            Forms::Params params;
            std::string message;
            std::vector<Navigator::Frame> frames = {};
            // Each provider's view (Provider::saveView: searches, filters, a form's choices)
            std::map<std::string, Forms::Params> providers = {};
            // How message is shown: a success or a note (an error holds the reload, so it never gets here)
            Forms::StatusKind kind = Forms::StatusKind::Success;
        };

        // What the log says when Manage is back after the nth reload, and when its
        // screens have been checked against the library read again (the screenshot
        // scripts in Scripts/test-build/screens wait for these)
        static std::string reopenedLine(unsigned n) { return "Manage reopened (reload " + std::to_string(n) + ")"; }
        static std::string restoredLine(unsigned n) { return "Manage's screens restored (reload " + std::to_string(n) + ")"; }

        void reopen(const Screen& screen) { reopen_ = screen; }

        // The RetroFE that came back up, once it's ready: the screen to open, once
        bool takeReopen(Screen& screen)
        {
            if (!reopen_ || reloading_) {
                return false;   // not before the reload it waits for
            }
            screen = *reopen_;
            reopen_.reset();
            ++reopened_;
            return true;
        }

        void reloading() { reloading_ = reopen_.has_value(); }

        // A new RetroFE: what reloading() kept is now its own
        void started() { reloading_ = false; }

        void shutdown()
        {
            if (!reloading_) {
                reopen_.reset();
            }
        }

        void clear()
        {
            reopen_.reset();
            reloading_ = false;
        }

        bool hasReopen() const { return reopen_.has_value(); }

        // How many times takeReopen gave a screen back, in this run of the program
        unsigned reopened() const { return reopened_; }

    private:
        std::optional<Screen> reopen_;
        bool reloading_ = false;
        unsigned reopened_ = 0;
    };

    // Where the user was on the screen restored after a reload, applied again
    // once the library has been read: a results row (a game, a launcher) isn't
    // there before, so focus fell to the first row. Not when the user pressed
    // something since, nor when the restored screen is no longer the one shown.
    class Refocus
    {
    public:
        void arm(const Forms::Focus& focus) { focus_ = focus; }
        void pressed() { focus_.reset(); }

        // Once the library is read: the focus to apply, once
        std::optional<Forms::Focus> take(bool sameScreen)
        {
            std::optional<Forms::Focus> focus = sameScreen ? focus_ : std::nullopt;
            focus_.reset();
            return focus;
        }

        bool armed() const { return focus_.has_value(); }

    private:
        std::optional<Forms::Focus> focus_;
    };
}
