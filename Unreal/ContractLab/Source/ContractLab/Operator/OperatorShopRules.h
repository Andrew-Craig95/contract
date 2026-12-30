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

// Fresh 100 HP target. Match point damage in AOperatorCharacter::TakeDamage,
// including truncation to whole armour points after each torso hit.
// Return 0 if no kill within 100 consecutive hits, never a false kill count.
constexpr int HitsToKill(float damage,float pierce,bool head,bool protectedZone){
    if(damage<=0.f)return 0;
    float health=100.f;
    int plate=protectedZone?100:0;
    for(int hits=1;hits<=100;++hits){
        float dealt=damage;
        if(plate>0){
            dealt=damage*pierce;
            if(!head){
                const float left=plate-(damage-dealt)*.6f;
                plate=left>0.f?static_cast<int>(left):0;
            }
        }
        health-=dealt;
        if(health<=0.f)return hits;
    }
    return 0;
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
