package local.tabbridge.viewer;

// Distances are in Android dp, independent of the stream's pixel dimensions.
// Require agreement on the axis so a pinch or a diagonal wobble cannot
// switch Spaces. A deliberate flick can end on the first finger lift.
final class Swipe {
    static String direction(float dx,float dy,long ms){
        float x=Math.abs(dx),y=Math.abs(dy);
        float travel=Math.max(x,y);
        if(travel<32 || (travel<48 && travel<Math.max(1,ms)*.38f))return null;
        if(x>1.35f*y)return dx<0?"next":"prev";
        if(y>1.35f*x)return dy<0?"mission":"windows";
        return null;
    }
}
