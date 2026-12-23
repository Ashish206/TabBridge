#pragma once
static NSRect tbFitControls(NSRect frame,NSRect workArea){
    NSRect visible=NSInsetRect(workArea,4,4);
    if(NSIsEmptyRect(visible))return frame;
    frame.size.height=MIN(frame.size.height,visible.size.height);
    frame.size.width=MIN(frame.size.width,visible.size.width);
    frame.origin.x=MIN(MAX(NSMinX(frame),NSMinX(visible)),NSMaxX(visible)-frame.size.width);
    frame.origin.y=MIN(MAX(NSMinY(frame),NSMinY(visible)),NSMaxY(visible)-frame.size.height);
    return frame;
}
