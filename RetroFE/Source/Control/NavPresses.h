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

#include <cstddef>
#include <deque>
#include <map>

// Presses of the arrow controls (up, down, left, right), in the order they
// came, until RetroFE acts on them. RetroFE reads input only once a menu has
// stopped moving (RetroFE::processUserInput), and then sees only which keys
// are down now: a tap that began and ended during a scroll or a highlight
// animation was lost, and the menu stayed put (round 48). Counted from input
// events, which SDL keeps until they're read, a press of that kind still moves
// the menu once. No SDL here, so retrofe_tests checks it.
class NavPresses
{
public:
    enum Key { Up, Down, Left, Right };
    // More than this many waiting presses are dropped (a key stuck on a pad, say)
    static constexpr size_t limit = 16;

    // An input event says whether input id (one of those mapped to key; a key may
    // have several: arrows, a d-pad, a stick) is down. A press is the key going
    // from no input down to one down. A key's auto-repeat isn't a press: it can
    // come for a key already let go of by resetStates (repeat = SDL's repeat flag).
    void input(size_t id, Key key, bool down, bool repeat = false)
    {
        auto it = down_.find(id);
        if (!down) {
            if (it != down_.end()) down_.erase(it);
            return;
        }
        if (it != down_.end()) return;
        bool wasDown = keyDown(key);
        down_[id] = key;
        if (!wasDown && !repeat && presses_.size() < limit) presses_.push_back(key);
    }

    bool empty() const { return presses_.empty(); }
    size_t size() const { return presses_.size(); }
    // The oldest press waiting (only when !empty())
    Key front() const { return presses_.front(); }
    // Acted on the oldest press; false if it wasn't key's
    bool pop(Key key)
    {
        if (presses_.empty() || presses_.front() != key) return false;
        presses_.pop_front();
        return true;
    }
    // Forget the presses waiting; keys held stay held
    void clear() { presses_.clear(); }
    // Forget everything, as UserInput::resetStates does with keys held
    void reset()
    {
        presses_.clear();
        down_.clear();
    }

private:
    bool keyDown(Key key) const
    {
        for (const auto& entry : down_) {
            if (entry.second == key) return true;
        }
        return false;
    }

    std::map<size_t, Key> down_;   // the inputs down now, by id
    std::deque<Key> presses_;
};

// How a menu moves with the arrows. In a horizontal menu left and right move
// the menu and up and down change the playlist; in a vertical one it's the
// other way round. Kiosk mode locks the playlist.
namespace Nav
{
    enum class Move { None, Forward, Back, PlaylistForward, PlaylistBack };

    inline Move move(NavPresses::Key key, bool horizontal)
    {
        switch (key) {
        case NavPresses::Right: return horizontal ? Move::Forward : Move::PlaylistForward;
        case NavPresses::Left:  return horizontal ? Move::Back : Move::PlaylistBack;
        case NavPresses::Down:  return horizontal ? Move::PlaylistForward : Move::Forward;
        case NavPresses::Up:    return horizontal ? Move::PlaylistBack : Move::Back;
        }
        return Move::None;
    }

    inline bool playlist(Move move) { return move == Move::PlaylistForward || move == Move::PlaylistBack; }

    struct Choice
    {
        Move move = Move::None;
        NavPresses::Key key = NavPresses::Up;
        bool press = false;   // a press waiting, rather than a key held down
    };

    // What the arrows do now: the oldest press waiting, else a key held down
    // (it repeats, faster each time: ScrollingList::updateScrollPeriod), in
    // upstream's order: the playlist keys first, then forward before back.
    // Presses of a locked playlist are dropped.
    inline Choice choose(NavPresses& presses, const bool held[4], bool horizontal, bool kiosk)
    {
        Choice choice;
        while (!presses.empty()) {
            NavPresses::Key key = presses.front();
            Move m = move(key, horizontal);
            if (kiosk && playlist(m)) {
                presses.pop(key);
                continue;
            }
            choice.move = m;
            choice.key = key;
            choice.press = true;
            return choice;
        }
        const NavPresses::Key order[] = {
            horizontal ? NavPresses::Down : NavPresses::Right, horizontal ? NavPresses::Up : NavPresses::Left,
            horizontal ? NavPresses::Right : NavPresses::Down, horizontal ? NavPresses::Left : NavPresses::Up,
        };
        for (NavPresses::Key key : order) {
            Move m = move(key, horizontal);
            if (held[key] && !(kiosk && playlist(m))) {
                choice.move = m;
                choice.key = key;
                return choice;
            }
        }
        return choice;
    }
}
