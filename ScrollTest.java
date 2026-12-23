package local.tabbridge.viewer;
public final class ScrollTest {
    static int gesture(int step,int delay,int sign){
        Scroll s=new Scroll();s.begin(140,800,0,2);
        int total=0;
        for(int i=1;i<=12;i++){
            if(s.move(140+i%2,800+sign*i*step,i*8))total+=s.dy;
        }
        assert Math.abs(total-sign*step*12*.74)<1;
        s.release(96+delay);
        assert s.vx==0;
        return s.vy;
    }
    public static void main(String[] args){
        int slow=gesture(5,1,1),fast=gesture(42,1,1);
        assert slow>0&&fast>slow*6&&fast<9301;
        assert gesture(42,1,-1)==-fast;
        assert gesture(42,100,1)==0;
        assert gesture(200,1,1)==9300;
        assert gesture(1,1,1)==0;
        System.out.println("Release speed, direction, pause, fractional travel and flick cap passed.");
    }
}
