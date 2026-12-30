#pragma once
#include "OperatorRules.h"

// Shared by the server purchase path and the owner-only shop display.
// Costs are signed. A negative cost returns money to both wallet and bank.
namespace OperatorShopRules {
enum class Action { Buy, Swap, Refund, Kept, Banned, Unavailable };

struct Quote {
    Action What;
    int Cost;
    constexpr bool Available() const {
        return What==Action::Buy || What==Action::Swap || What==Action::Refund;
    }
    constexpr bool Fits(int wallet) const { return Available() && Cost<=wallet; }
};

constexpr Quote Gun(int price,int paid,bool held,bool banned) {
    if(held)return paid>0 ? Quote{Action::Refund,-paid} : Quote{Action::Kept,0};
    if(banned)return {Action::Banned,0};
    if(price<=0)return {Action::Unavailable,0};
    return {paid>0?Action::Swap:Action::Buy,price-paid};
}

// A stack can contain grenades carried over from a previous win. Only the
// ones purchased this round are refundable, and only at the stack limit.
constexpr Quote Stack(int price,int held,int bought,int limit) {
    if(held<limit)return {Action::Buy,price};
    if(bought<=0)return {Action::Kept,0};
    return {Action::Refund,-price*bought};
}

struct Budget {
    int Wallet;
    int Bank;
    int DebtOnLoss;
    constexpr Budget Purchase(int cost) const {return {Wallet-cost,Bank-cost,DebtOnLoss};}
    constexpr Budget Transfer(int amount) const {return {Wallet-amount,Bank,DebtOnLoss};}
    constexpr Budget Perk(int price,int lossFee,int seats,int seat,bool later) const {
        return later ? Budget{Wallet,Bank,lossFee} :
            Budget{Wallet-OperatorRules::Share(price,seats,seat),Bank-price,0};
    }
    constexpr int Next(int streak,int seats,bool reset,bool overtime) const {
        return OperatorRules::AfterLoss(Bank,streak,DebtOnLoss,seats,reset,overtime);
    }
};
}
