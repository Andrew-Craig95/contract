#pragma once

// Client presentation and authoritative match start use the same checks.
// No client supplies the counts or decides who owns the room.
namespace ContractLobby {
constexpr int Capacity = 5;
enum Action { Ready = 0, Switch = 1, Start = 2 };
enum class Gate { Empty, Unbalanced, Pending, Open };
struct Room {
    int count[2] = {};
    int ready[2] = {};

    void Add(int team, bool isReady) {
        if(team != 0 && team != 1) return;
        ++count[team];
        if(isReady) ++ready[team];
    }
    bool CanSwitch(int team) const {
        return (team==0 || team==1) && count[1-team] < Capacity;
    }
    Gate Check() const {
        if(!count[0] || !count[1]) return Gate::Empty;
        if(count[0]!=count[1] || count[0]>Capacity) return Gate::Unbalanced;
        if(ready[0]!=count[0] || ready[1]!=count[1]) return Gate::Pending;
        return Gate::Open;
    }
    bool CanStart(bool waiting, bool host) const {
        return waiting && host && Check()==Gate::Open;
    }
};
}
