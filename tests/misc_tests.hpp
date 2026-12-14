#pragma once
void TestMisc() {
    using namespace gm;
    require(FlightKeyStep(VK_SPACE,false,true,false,true,false)==1,"flight Space press moves up once");
    require(FlightKeyStep(VK_CONTROL,false,true,false,true,false)==-1&&
        FlightKeyStep(VK_LCONTROL,false,true,false,true,false)==-1&&
        FlightKeyStep(VK_RCONTROL,false,true,false,true,false)==-1,"flight accepts both Ctrl keys");
    require(FlightKeyStep(VK_SPACE,true,true,false,true,false)==0&&
        FlightKeyStep(VK_CONTROL,true,true,false,true,false)==0,"flight ignores held-key autorepeat");
    require(!FlightKeyStep(VK_SPACE,false,false,false,true,false)&&
        !FlightKeyStep(VK_SPACE,false,true,true,true,false)&&
        !FlightKeyStep(VK_SPACE,false,true,false,false,false)&&
        !FlightKeyStep(VK_SPACE,false,true,false,true,true),"flight respects switch, menu, focus and hotkey capture");
    require(!FlightKeyStep('W',false,true,false,true,false),"flight does not consume normal movement keys");
    Vec3 point{4,20,-7},target{};
    require(FlightTarget(point,1,target)&&target.x==4&&target.y==21&&target.z==-7,"flight changes world Y by exactly one");
    require(FlightTarget(target,1,target)&&target.y==22&&FlightTarget(target,-1,target)&&target.y==21,
        "flight preserves multiple presses and reverses with Ctrl");
    require(!FlightTarget(Vec3{0,NAN,0},1,target)&&!FlightTarget(Vec3{0,1000000,0},1,target)&&
        !FlightTarget(point,2,target),"flight rejects invalid positions and invalid increments");
    require(SuppressLocalGravity(true,12,12,true)&&!SuppressLocalGravity(true,12,13,true)&&
        !SuppressLocalGravity(true,0,0,true),"zero gravity only affects the known local character");
    require(!SuppressLocalGravity(false,12,12,true)&&!SuppressLocalGravity(true,12,12,false),
        "zero gravity falls back when disabled or the player snapshot expires");
}
