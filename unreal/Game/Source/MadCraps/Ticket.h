#pragma once
#include <cmath>
namespace Ticket {
enum class Status { Up, Travel, Won, Lost, Push };
struct Result { Status State; double Net; };
inline Result Read(double Stake,double Return,bool Moving,bool Barred){
    if(Return<0) return {Status::Lost,-Stake};
    if(Return==0) return {Moving?Status::Travel:Barred?Status::Push:Status::Up,0};
    const double Profit=Return-Stake;
    if(std::abs(Profit)<.0001) return {Status::Push,0};
    return {Profit>0?Status::Won:Status::Lost,Profit};
}
}
