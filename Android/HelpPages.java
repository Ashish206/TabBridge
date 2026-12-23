package local.tabbridge.viewer;
import android.app.AlertDialog;
import android.graphics.*;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.util.*;
final class HelpPages {
    final Viewer app;
    final ArrayList<String> names=new ArrayList<>();
    final ArrayList<ArrayList<String>> pages=new ArrayList<>();
    LinearLayout rows;
    ScrollView scroll;
    int dp(int x){return Math.round(x*app.getResources().getDisplayMetrics().density);}
    HelpPages(Viewer a){app=a;}
    void open(){
        try(BufferedReader in=new BufferedReader(new InputStreamReader(app.getAssets().open("Guide.txt"),"UTF-8"))){
            String line;
            while((line=in.readLine())!=null){
                if(line.startsWith("# ")){names.add(line.substring(2));pages.add(new ArrayList<>());}
                else if(line.contains("|"))pages.get(pages.size()-1).add(line);
            }
        }catch(IOException e){Toast.makeText(app,"Help unavailable",1).show();return;}
        LinearLayout body=new LinearLayout(app);body.setOrientation(LinearLayout.VERTICAL);
        body.setPadding(dp(18),0,dp(18),0);
        Spinner topics=new Spinner(app);
        ArrayAdapter<String> menu=new ArrayAdapter<>(app,android.R.layout.simple_spinner_item,names);
        menu.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        topics.setAdapter(menu);topics.setContentDescription("Choose a help topic");body.addView(topics,-1,dp(48));
        scroll=new ScrollView(app);rows=new LinearLayout(app);rows.setOrientation(LinearLayout.VERTICAL);
        scroll.addView(rows);body.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
        topics.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener(){
            public void onItemSelected(AdapterView<?> p,View v,int i,long id){render(i);}
            public void onNothingSelected(AdapterView<?> p){}
        });
        int h=app.getResources().getDisplayMetrics().heightPixels;
        body.setLayoutParams(new ViewGroup.LayoutParams(-1,Math.min(dp(580),Math.max(dp(145),h-dp(186)))));
        AlertDialog dialog=new AlertDialog.Builder(app).setView(body).setPositiveButton("Done",null).create();
        dialog.show();
        body.getLayoutParams().height=Math.min(dp(580),Math.max(dp(145),h-dp(186)));body.requestLayout();
    }
    void render(int i){
        rows.removeAllViews();
        try(InputStream in=app.getAssets().open("lesson"+(i+1)+".png")){
            ImageView pic=new ImageView(app);pic.setImageBitmap(BitmapFactory.decodeStream(in));pic.setAdjustViewBounds(true);
            pic.setContentDescription(names.get(i));rows.addView(pic,-1,-2);
        }catch(IOException ignored){}
        int index=1;
        for(String line:pages.get(i)){
            int k=line.indexOf('|');
            TextView heading=new TextView(app);heading.setTypeface(Typeface.DEFAULT_BOLD);heading.setTextSize(17);
            heading.setPadding(0,dp(18),0,dp(5));heading.setText(index+++"   "+line.substring(0,k));rows.addView(heading);
            TextView detail=new TextView(app);detail.setText(line.substring(k+1));detail.setTextSize(15);detail.setLineSpacing(0,1.16f);
            rows.addView(detail);
        }
        rows.setPadding(0,0,0,dp(18));scroll.post(()->scroll.scrollTo(0,0));
    }
}
