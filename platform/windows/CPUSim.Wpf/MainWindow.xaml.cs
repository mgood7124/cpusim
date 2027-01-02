using Microsoft.Win32;
using System.Windows;
using System.Windows.Controls;
namespace CPUSim;
public partial class MainWindow : Window
{
 private IntPtr sim; private SimulatorWorker? worker; private bool disposed,changingPreset; private int refreshQueued;
 public MainWindow(){InitializeComponent();ComponentLibrary.Populate(ComponentPalette,AddComponent);Simulator.SelectionChanged+=OnSelectionChanged;try{
  sim=Native.cpusim_create();if(sim==IntPtr.Zero)throw new InvalidOperationException("The embedded native simulator could not be initialized.");
  Simulator.Handle=sim;worker=new SimulatorWorker(sim);worker.SnapshotReady+=QueueSnapshotRefresh;
  worker.WorkerError+=message=>{if(Dispatcher.HasShutdownStarted||Dispatcher.HasShutdownFinished)return;try{Dispatcher.BeginInvoke(()=>{if(!disposed){StatusText.Text=message;RunButton.Content="Run";}});}catch(InvalidOperationException){}};
  RefreshSnapshot();
  if(Environment.GetCommandLineArgs().Contains("--smoke-test",StringComparer.OrdinalIgnoreCase)){var timer=new System.Windows.Threading.DispatcherTimer{Interval=TimeSpan.FromSeconds(2)};timer.Tick+=(_,_)=>{timer.Stop();Close();};timer.Start();}
 }catch(Exception ex){sim=IntPtr.Zero;Simulator.Handle=IntPtr.Zero;StatusText.Text="Startup failed";MetricsText.Text=ex.GetType().Name+": "+ex.Message;MessageBox.Show("CPUSim could not initialize.\n\n"+ex,"CPUSim startup error",MessageBoxButton.OK,MessageBoxImage.Error);}}
 private void WindowPreset_SelectionChanged(object sender,SelectionChangedEventArgs e){if(!IsLoaded||changingPreset||WindowPreset.SelectedItem is not ComboBoxItem item)return;ApplyPreset(item.Tag?.ToString()??"default");}
 private void ApplyPreset(string preset){if(!IsLoaded)return;changingPreset=true;try{
  double viewportW=preset=="psp"?480:preset=="android"?412:640,viewportH=preset=="psp"?272:preset=="android"?915:480;
  var area=SystemParameters.WorkArea;const double margin=20;
  double chromeW=Math.Max(0,ActualWidth-RootLayout.ActualWidth),chromeH=Math.Max(0,ActualHeight-RootLayout.ActualHeight);
  double fixedRows=Math.Max(0,RootLayout.ActualHeight-Simulator.ActualHeight);
  double availableW=Math.Max(1,area.Width-(margin*2)-chromeW),availableH=Math.Max(1,area.Height-(margin*2)-chromeH-fixedRows);
  if(preset=="android"||preset=="psp"){
   double scale=Math.Min(1.0,Math.Min(availableW/viewportW,availableH/viewportH));
   viewportW=Math.Floor(viewportW*scale);viewportH=Math.Floor(viewportH*scale);
  }
  Width=Math.Min(area.Width-(margin*2),viewportW+chromeW);
  Height=Math.Min(area.Height-(margin*2),viewportH+fixedRows+chromeH);
  // Keep the resized window fully inside the usable work area, including when
  // the previous window position was on another monitor or partly off-screen.
  Left=Math.Clamp(double.IsFinite(Left)?Left:area.Left+margin,area.Left+margin,Math.Max(area.Left+margin,area.Right-Width-margin));
  Top=Math.Clamp(double.IsFinite(Top)?Top:area.Top+margin,area.Top+margin,Math.Max(area.Top+margin,area.Bottom-Height-margin));
  StatusText.Text=preset=="psp"?"PSP viewport preset":preset=="android"?"Android viewport preset (screen-fitted)":"Resizable desktop viewport";
 }finally{changingPreset=false;}}
 private void QueueSnapshotRefresh(){if(Dispatcher.HasShutdownStarted||Dispatcher.HasShutdownFinished||Interlocked.Exchange(ref refreshQueued,1)!=0)return;try{Dispatcher.BeginInvoke(()=>{try{RefreshSnapshot();}finally{Interlocked.Exchange(ref refreshQueued,0);}});}catch(InvalidOperationException){Interlocked.Exchange(ref refreshQueued,0);}}
 private void RefreshSnapshot(){if(disposed||sim==IntPtr.Zero)return;Native.cpusim_memory(sim,out uint current,out uint peak,out uint limit);Simulator.InvalidateVisual();MetricsText.Text=$"Ticks: {Native.cpusim_ticks(sim)} | Gates: {Native.cpusim_gate_count(sim)} | Wires: {Native.cpusim_wire_count(sim)} | Memory: {current/1048576.0:F1} / {limit/1048576.0:F0} MiB (peak {peak/1048576.0:F1} MiB)";}
 private async void Open_Click(object sender,RoutedEventArgs e){var d=new OpenFileDialog{Filter="CPUSim project (*.cps)|*.cps|All files (*.*)|*.*"};if(d.ShowDialog()==true)try{if(worker==null||!await worker.LoadAsync(d.FileName))MessageBox.Show("Could not load project.");else StatusText.Text=d.FileName;}catch(Exception ex){MessageBox.Show(ex.ToString());}}
 private async void Save_Click(object sender,RoutedEventArgs e){var d=new SaveFileDialog{Filter="CPUSim project (*.cps)|*.cps",DefaultExt=".cps"};if(d.ShowDialog()==true)try{if(worker==null||!await worker.SaveAsync(d.FileName))MessageBox.Show("Could not save project.");else StatusText.Text="Saved "+d.FileName;}catch(Exception ex){MessageBox.Show(ex.ToString());}}
 private void AddComponent(ComponentDescriptor component){
  if(worker==null)return;var p=Simulator.GatePositionAtViewportCenter;
  int x=(int)Math.Clamp(Math.Round(p.X),-30000,30000),y=(int)Math.Clamp(Math.Round(p.Y),-30000,30000);
  worker.AddGate(component.Type,x,y,component.Name);StatusText.Text="Added "+component.Name+".";
 }
 private void OnSelectionChanged(int[] ids){SelectionText.Text=ids.Length==0?"No selection":ids.Length+" selected";StatusText.Text=ids.Length==0?"Ready": "Selected "+string.Join(", ",ids);}
 private void EditChip_Click(object sender,RoutedEventArgs e){
  int[] ids=Simulator.SelectedGates;if(ids.Length!=1||worker==null||sim==IntPtr.Zero){StatusText.Text="Select one custom-chip output to edit.";return;}
  try{var editor=new ChipEditorWindow(sim,ids[0]){Owner=this};editor.ShowDialog();worker.Refresh();StatusText.Text="Custom-chip editor closed; parent instance refreshed.";}
  catch(Exception ex){StatusText.Text="Could not open chip editor: "+ex.Message;}
 }
 private void ConnectSelection(int input){
  int[] ids=Simulator.SelectedGates;if(worker==null||ids.Length!=2){StatusText.Text="Select exactly two gates: source first, destination second.";return;}
  worker.Connect(ids[0],ids[1],input);StatusText.Text=$"Connecting gate {ids[0]} to input {(input==0?"A":"B")} of gate {ids[1]}.";
 }
 private void ConnectA_Click(object sender,RoutedEventArgs e)=>ConnectSelection(0);
 private void ConnectB_Click(object sender,RoutedEventArgs e)=>ConnectSelection(1);
 private async void CreateChip_Click(object sender,RoutedEventArgs e){
  int[] ids=Simulator.SelectedGates;if(worker==null||ids.Length==0){StatusText.Text="Select connected components first.";return;}
  var p=Simulator.GatePositionAtViewportCenter;string name=string.IsNullOrWhiteSpace(ChipNameBox.Text)?"Custom chip":ChipNameBox.Text.Trim();
  try{int outputs=await worker.CreateChipAsync(ids,(int)p.X,(int)p.Y,name);StatusText.Text=outputs>0?$"Created reusable chip '{name}' with {outputs} output(s). Nested chips are preserved.":"Could not create chip: selection must form a valid combinational component."; }catch(Exception ex){StatusText.Text="Chip creation failed: "+ex.Message;}
 }
 private async void DuplicateChip_Click(object sender,RoutedEventArgs e){
  int[] ids=Simulator.SelectedGates;if(worker==null||ids.Length!=1){StatusText.Text="Select one custom-chip output to duplicate.";return;}
  var p=Simulator.GatePositionAtViewportCenter;string name=string.IsNullOrWhiteSpace(ChipNameBox.Text)?"Custom chip":ChipNameBox.Text.Trim();
  try{int outputs=await worker.DuplicateChipAsync(ids[0],(int)p.X,(int)p.Y,name);StatusText.Text=outputs>0?$"Duplicated chip '{name}' ({outputs} output(s)).":"The selected gate is not a custom-chip instance."; }catch(Exception ex){StatusText.Text="Chip duplication failed: "+ex.Message;}
 }
 private void Step_Click(object sender,RoutedEventArgs e)=>worker?.Step();
 private void Run_Click(object sender,RoutedEventArgs e){bool start=RunButton.Content?.ToString()!="Pause";RunButton.Content=start?"Pause":"Run";worker?.SetRunning(start);}
 private void Reset_Click(object sender,RoutedEventArgs e){RunButton.Content="Run";worker?.Reset();StatusText.Text="Simulation reset.";}
 protected override void OnClosed(EventArgs e){if(!disposed){disposed=true;Simulator.Handle=IntPtr.Zero;worker?.Dispose();worker=null;if(sim!=IntPtr.Zero){Native.cpusim_destroy(sim);sim=IntPtr.Zero;}}base.OnClosed(e);}
}
