package local.tabbridge.viewer;
public class MicPolicyTest {
    public static void main(String[] args){
        assert MicPolicy.prompt(false,false);
        assert !MicPolicy.prompt(false,true);
        assert !MicPolicy.prompt(true,false);
        for(int i=0;i<8;i++)
            assert MicPolicy.forConnect((i&1)!=0,(i&2)!=0,(i&4)!=0)==(i==7);
        for(int i=0;i<16;i++)
            assert MicPolicy.mayStart((i&1)!=0,(i&2)!=0,(i&4)!=0,(i&8)!=0)==(i==15);
        assert MicPolicy.problem(409).contains("Input");
        assert MicPolicy.problem(503).contains("driver");
        System.out.println("First launch prompt, denial, one-button Connect, remote request isolation, foreground, pairing and input errors passed.");
    }
}
