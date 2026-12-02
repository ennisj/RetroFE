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
#include "TestSupport.h"
#include "../Source/Control/NavPresses.h"

using namespace Test;

namespace
{
    const bool none[4] = { false, false, false, false };

    // Taps key on input id: down and up, as two events read together later
    void tap(NavPresses& presses, size_t id, NavPresses::Key key)
    {
        presses.input(id, key, true);
        presses.input(id, key, false);
    }
}

static Test::Suite navPressesSuite("nav-presses", [] {
    run("a tap read after it ended still counts once", [] {
        NavPresses presses;
        tap(presses, 0, NavPresses::Right);
        check(presses.size() == 1, "one press");
        check(presses.front() == NavPresses::Right, "of right");
        check(!presses.pop(NavPresses::Left), "popping another key's press does nothing");
        check(presses.pop(NavPresses::Right) && presses.empty(), "acted on");
    });

    run("each tap is a press, in order", [] {
        NavPresses presses;
        tap(presses, 0, NavPresses::Right);
        tap(presses, 0, NavPresses::Right);
        tap(presses, 1, NavPresses::Left);
        tap(presses, 0, NavPresses::Right);
        check(presses.size() == 4, "four presses");
        const NavPresses::Key order[] = { NavPresses::Right, NavPresses::Right, NavPresses::Left, NavPresses::Right };
        for (NavPresses::Key key : order) {
            check(presses.front() == key && presses.pop(key), "in the order pressed");
        }
    });

    run("a key held is one press: repeats and more events don't add", [] {
        NavPresses presses;
        presses.input(0, NavPresses::Right, true);
        presses.input(0, NavPresses::Right, true, true);   // SDL's key repeat
        presses.input(0, NavPresses::Right, true);         // a stick moving further
        check(presses.size() == 1, "held: one press");
        presses.input(0, NavPresses::Right, false);
        presses.input(0, NavPresses::Right, false);
        check(presses.size() == 1, "let go: still one");
    });

    run("two inputs of one key down together are one press", [] {
        // A pad's d-pad as a hat and as a controller button, both mapped to right
        NavPresses presses;
        presses.input(3, NavPresses::Right, true);
        presses.input(7, NavPresses::Right, true);
        presses.input(3, NavPresses::Right, false);
        check(presses.size() == 1, "one press while either is down");
        presses.input(3, NavPresses::Right, true);
        check(presses.size() == 1, "the other still held it down");
        presses.input(3, NavPresses::Right, false);
        presses.input(7, NavPresses::Right, false);
        presses.input(7, NavPresses::Right, true);
        check(presses.size() == 2, "down again after both were up: a second press");
    });

    run("after a reset a key still held repeating isn't a press", [] {
        NavPresses presses;
        presses.input(0, NavPresses::Left, true);
        presses.reset();
        check(presses.empty(), "reset forgets the press");
        presses.input(0, NavPresses::Left, true, true);
        check(presses.empty(), "its repeat isn't a press");
        presses.input(0, NavPresses::Left, false);
        tap(presses, 0, NavPresses::Left);
        check(presses.size() == 1, "the next tap is");
    });

    run("clear forgets the presses but keys held stay held", [] {
        NavPresses presses;
        presses.input(0, NavPresses::Down, true);
        presses.clear();
        check(presses.empty(), "cleared");
        presses.input(0, NavPresses::Down, true);
        check(presses.empty(), "still the same hold");
    });

    run("presses past the limit are dropped", [] {
        NavPresses presses;
        for (size_t i = 0; i < NavPresses::limit + 5; ++i) {
            tap(presses, 0, NavPresses::Right);
        }
        check(presses.size() == NavPresses::limit, "at most the limit wait");
    });

    run("the arrows' moves in horizontal and vertical menus", [] {
        check(Nav::move(NavPresses::Right, true) == Nav::Move::Forward, "horizontal right: forward");
        check(Nav::move(NavPresses::Left, true) == Nav::Move::Back, "horizontal left: back");
        check(Nav::move(NavPresses::Down, true) == Nav::Move::PlaylistForward, "horizontal down: next playlist");
        check(Nav::move(NavPresses::Up, true) == Nav::Move::PlaylistBack, "horizontal up: previous playlist");
        check(Nav::move(NavPresses::Down, false) == Nav::Move::Forward, "vertical down: forward");
        check(Nav::move(NavPresses::Up, false) == Nav::Move::Back, "vertical up: back");
        check(Nav::move(NavPresses::Right, false) == Nav::Move::PlaylistForward, "vertical right: next playlist");
        check(Nav::move(NavPresses::Left, false) == Nav::Move::PlaylistBack, "vertical left: previous playlist");
    });

    run("a press waiting goes before a key held; nothing: no move", [] {
        NavPresses presses;
        check(Nav::choose(presses, none, true, false).move == Nav::Move::None, "nothing pressed");
        tap(presses, 0, NavPresses::Left);
        const bool right[4] = { false, false, false, true };
        Nav::Choice choice = Nav::choose(presses, right, true, false);
        check(choice.move == Nav::Move::Back && choice.press && choice.key == NavPresses::Left, "the press first");
        check(presses.size() == 1, "choosing doesn't take it");
        presses.pop(choice.key);
        choice = Nav::choose(presses, right, true, false);
        check(choice.move == Nav::Move::Forward && !choice.press && choice.key == NavPresses::Right, "then the key held");
    });

    run("keys held in upstream's order: playlist first, forward before back", [] {
        NavPresses presses;
        const bool all[4] = { true, true, true, true };
        check(Nav::choose(presses, all, true, false).move == Nav::Move::PlaylistForward, "horizontal: down first");
        check(Nav::choose(presses, all, false, false).move == Nav::Move::PlaylistForward, "vertical: right first");
        const bool leftRight[4] = { false, false, true, true };
        check(Nav::choose(presses, leftRight, true, false).move == Nav::Move::Forward, "right before left");
        const bool upOnly[4] = { true, false, false, false };
        check(Nav::choose(presses, upOnly, false, false).move == Nav::Move::Back, "vertical up: back");
    });

    run("kiosk mode: the playlist keys do nothing, their presses are dropped", [] {
        NavPresses presses;
        tap(presses, 0, NavPresses::Down);
        tap(presses, 1, NavPresses::Right);
        Nav::Choice choice = Nav::choose(presses, none, true, true);
        check(choice.move == Nav::Move::Forward && choice.press, "the down press is skipped for the right one");
        check(presses.size() == 1 && presses.front() == NavPresses::Right, "and dropped");
        presses.clear();
        const bool down[4] = { false, true, false, false };
        check(Nav::choose(presses, down, true, true).move == Nav::Move::None, "down held: nothing");
        check(Nav::choose(presses, down, true, false).move == Nav::Move::PlaylistForward, "unlocked: the playlist");
    });

    run("taps during a scroll: each moves the menu once, then the hold repeats", [] {
        // RetroFE reads input only when the menu is idle: three taps came while it
        // moved, the third still held. Each read takes one press (scrollStep).
        NavPresses presses;
        tap(presses, 0, NavPresses::Right);
        tap(presses, 0, NavPresses::Right);
        presses.input(0, NavPresses::Right, true);
        const bool right[4] = { false, false, false, true };
        int moves = 0;
        int fromPresses = 0;
        for (int read = 0; read < 5; ++read) {
            Nav::Choice choice = Nav::choose(presses, right, true, false);
            if (choice.move == Nav::Move::Forward) {
                ++moves;
                if (choice.press) {
                    ++fromPresses;
                    presses.pop(choice.key);
                }
            }
        }
        check(fromPresses == 3, "three presses, three steps");
        check(moves == 5, "then the key held repeats");
        presses.input(0, NavPresses::Right, false);
        check(Nav::choose(presses, none, true, false).move == Nav::Move::None, "let go: it stops");
    });
});
