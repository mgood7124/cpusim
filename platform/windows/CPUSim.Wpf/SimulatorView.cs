using System.Windows;
using System.Windows.Media;
namespace CPUSim;
public sealed class SimulatorView : FrameworkElement {
 public IntPtr Handle { get; set; }
 static readonly Brush[] GateBrushes = { Brushes.DodgerBlue, Brushes.MediumSeaGreen, Brushes.MediumPurple, Brushes.DarkOrange, Brushes.Goldenrod, Brushes.IndianRed, Brushes.SlateBlue, Brushes.Teal, Brushes.CadetBlue, Brushes.Gray };
 public SimulatorView(){ SnapsToDevicePixels=true; }
 protected override void OnRender(DrawingContext dc) {
  base.OnRender(dc);
  dc.DrawRectangle(new SolidColorBrush(Color.FromRgb(17,24,32)),null,new Rect(RenderSize));
  if(Handle==IntPtr.Zero)return;
  var grid=new Pen(new SolidColorBrush(Color.FromRgb(31,43,55)),1);
  for(double x=0;x<RenderSize.Width;x+=24)dc.DrawLine(grid,new Point(x,0),new Point(x,RenderSize.Height));
  for(double y=0;y<RenderSize.Height;y+=24)dc.DrawLine(grid,new Point(0,y),new Point(RenderSize.Width,y));
  Native.cpusim_capture(Handle);
  int gc=Native.cpusim_gate_count(Handle),wc=Native.cpusim_wire_count(Handle);
  var points=new Point[gc];
  for(int i=0;i<gc;i++){Native.cpusim_gate(Handle,i,out int x,out int y,out _,out _);points[i]=new Point(80+x*2,70+y*2);}
  var wirePen=new Pen(new SolidColorBrush(Color.FromRgb(107,133,151)),2);
  for(int i=0;i<wc;i++){if(Native.cpusim_wire(Handle,i,out int f,out int t,out _)!=0&&f>=0&&f<gc&&t>=0&&t<gc)dc.DrawLine(wirePen,points[f],points[t]);}
  for(int i=0;i<gc;i++){
   Native.cpusim_gate(Handle,i,out _,out _,out int type,out int value);
   var fill=GateBrushes[Math.Clamp(type,0,GateBrushes.Length-1)];
   dc.DrawRoundedRectangle(fill,new Pen(value!=0?Brushes.White:Brushes.Gray,1.5),new Rect(points[i].X-20,points[i].Y-13,40,26),6,6);
   var label=new FormattedText(type.ToString(),System.Globalization.CultureInfo.InvariantCulture,FlowDirection.LeftToRight,new Typeface("Segoe UI"),11,Brushes.White,VisualTreeHelper.GetDpi(this).PixelsPerDip);
   dc.DrawText(label,new Point(points[i].X-label.Width/2,points[i].Y-label.Height/2));
  }
 }
}
