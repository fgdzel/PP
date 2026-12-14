#pragma once
void TestAutoDrop() {
    using namespace gm;
    {
        DropInterval interval;
        require(ClampAutoDropInterval(0)==500&&ClampAutoDropInterval(60001)==60000,"drop interval bounds preserve minimum pacing");
        require(!interval.Ready(1000,5000)&&interval.Remaining(1000,5000)==5000,"first eligible stack waits for collection to accumulate");
        require(!interval.Ready(5999,5000)&&interval.Ready(6000,5000),"configured delay gates the first drop");
        interval.Sent(6000);
        require(!interval.Ready(10999,5000)&&interval.Ready(11000,5000),"next drop waits the full configured interval");
        require(!interval.Ready(11000,10000)&&interval.Remaining(11000,10000)==5000,"increasing interval extends the active wait");
        require(interval.Ready(11000,1000),"decreasing interval applies without restarting automation");
        interval.Sent(11000);
        require(!interval.Ready(11001,1000),"dispatch starts a new delay instead of a catch-up burst");
        interval.Reset();
        require(!interval.Ready(50000,5000),"new items after an empty bag receive an accumulation window");
        require(!interval.Ready(100,5000)&&interval.Remaining(100,5000)==5000,"clock rollback cannot bypass drop pacing");
    }
    std::vector<DropStack> bag{{10,1,5,0,false},{20,2,99,1,false},{30,3,20,2,false},{40,4,100,3,true},{50,5,0,4,false}};
    auto queue=SortedDropStacks(bag);
    require(queue.size()==3&&queue[0].guid==20&&queue[1].guid==30&&queue[2].guid==10,
        "temporary bag drops largest stack first and excludes locked/empty stacks");
    require(bag.front().guid==10&&bag[3].locked,"drop ordering does not reorder or modify game inventory");
    bag.push_back({5,6,99,5,false}); queue=SortedDropStacks(bag);
    require(queue[0].guid==5&&queue[1].guid==20,"equal stack counts have deterministic ordering");
    DropPending pending; pending.Begin(queue[0],100);
    require(pending.Observe(bag,600)==DropObservation::Waiting,"drop waits for inventory update before next dispatch");
    bag.back().count=105;
    require(pending.Observe(bag,1000)==DropObservation::Waiting,"collecting more of pending item is not a drop confirmation");
    require(pending.Observe(bag,5100)==DropObservation::WaitingDelayed&&pending.guid==5,"unchanged inventory keeps waiting after five seconds");
    require(pending.Observe(bag,60100)==DropObservation::WaitingDelayed&&
        pending.guid==5&&pending.config==6&&pending.before==99&&pending.sent==100,
        "one minute without confirmation preserves the original pending request");
    require(pending.Observe(bag,3600100)==DropObservation::WaitingDelayed&&pending.guid==5,
        "long inventory delays do not expire or clear the pending request");
    bag.back().count=98;
    require(pending.Observe(bag,3600600)==DropObservation::Changed&&!pending.guid,"a late stack decrease clears the pending request so dropping can resume");
    bag[2].count=150; queue=SortedDropStacks(bag);
    require(queue.front().guid==30,"each refreshed bag prioritizes its current largest stack");
    pending.Begin(queue.front(),3601000); bag.erase(bag.begin()+2);
    require(pending.Observe(bag,3601500)==DropObservation::Changed,"removed whole stack completes observation");
    require(!autoDropEnabled.load(),"automatic inventory drops start disabled");
    std::vector<DropStack> sources{{90,1,12,7,false,0},{91,2,40,3,false,2},{92,3,20,9,false,1}};
    auto merged=SortedDropStacks(sources);
    require(merged[0].guid==91&&merged[0].source==2&&merged[0].index==3&&
        merged[1].guid==92&&merged[1].source==1,
        "largest backup stack retains its source and index for revalidation");
    pending.Begin(merged.front(),100);
    sources[1].source=1;
    require(pending.Observe(sources,600)==DropObservation::Waiting,
        "same inventory item exposed by another backup source is not a completed drop");
    DropRelocation<Vec3> move;
    Vec3 origin{10,20,30},target{};
    move.Begin(origin,100);
    require(!move.Candidate(599,target)&&move.Candidate(600,target),"relocation waits before first placement attempt");
    require(target.x==12.5f&&target.y==20&&target.z==30,"first recovery target is horizontal and 2.5 units away");
    move.Sent(target,600);
    require(!move.Candidate(2000,origin),"pending teleport cannot dispatch a second teleport");
    require(!move.Arrived(target,1349)&&!move.Arrived(Vec3{10,20,30},1350),"arrival requires settling and actual position change");
    require(!move.Arrived(Vec3{target.x,23,target.z},1500),"arrival rejects a different floor");
    require(move.Arrived(target,1600)&&!move.active&&move.next==1,"confirmed arrival resumes drops while preserving search budget");
    move.Begin(target,1700);
    require(move.Candidate(2200,target)&&target.x==10&&target.z==32.5f,"rejected drop after moving searches around the original anchor");
    move.Sent(target,2200);
    require(!move.Arrived(Vec3{10,20,30},5200)&&!move.moving&&move.active,"unconfirmed teleport times out into another candidate");
    require(!move.Candidate(5699,target),"timed out teleport applies retry delay");
    uint64_t now=5700;
    for(unsigned i=2;i<16;++i,now+=500) {
        require(move.Candidate(now,target),"blocked area advances to the next candidate");
        float x=target.x-10,z=target.z-30;
        require(x*x+z*z<=16.001f&&target.y==20,"recovery never drifts beyond four units from its anchor");
    }
    require(!move.Candidate(now,target)&&move.active,"exhausting nearby candidates keeps auto recovery active");
    require(!move.Candidate(now+4999,target)&&move.Candidate(now+5000,target),"full area backs off five seconds then retries");
    require(target.x==12.5f&&target.z==30,"retry cycle retains the original anchor");
    move={}; move.Begin(Vec3{50,5,60},now+6000);
    require(move.Candidate(now+6500,target)&&target.x==52.5f&&target.y==5&&target.z==60,"confirmed drop resets the next recovery anchor");
}
