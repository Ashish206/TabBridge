package local.tabbridge.viewer;
public final class SwipeTest{
    public static void main(String[] args){
        assert "next".equals(Swipe.direction(-54,9,360));
        assert "prev".equals(Swipe.direction(34,8,74));
        assert "windows".equals(Swipe.direction(-9,63,120));
        assert "mission".equals(Swipe.direction(-1,-55,158));
        assert Swipe.direction(0,1,20)==null;
        assert Swipe.direction(-65,60,250)==null;
        assert Swipe.direction(37,12,400)==null;
        assert Swipe.direction(-27,-1,15)==null;
        System.out.println("Three-finger directions, fast flick and diagonal/tap rejection passed.");
    }
}
