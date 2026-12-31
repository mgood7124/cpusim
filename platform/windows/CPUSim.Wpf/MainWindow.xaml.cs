using Microsoft.Win32;
using System.Windows;
using System.Windows.Controls;
namespace CPUSim;
public partial class MainWindow : Window
{
 private IntPtr sim; private SimulatorWorker? worker; private bool disposed,changingPreset; private int refreshQueued;
 public MainWindow(){InitializeComponent();try{
  sim=Native.cpusim_create();if(sim==IntPtr.Zero)throw new InvalidOperationException("The embedded native simulator could not be initialized.");
  Simulator.Handle=sim;worker=new SimulatorWorker(sim);worker.SnapshotReady+=QueueSnapshotRefresh;
  worker.WorkerError+=message=>{if(Dispatcher.HasShutdownStarted||Dispatcher.HasShutdownFinished)return;try{Dispatcher.BeginInvoke(()=>{if(!disposed){StatusText.Text=message;RunButton.Content="Run";}});}catch(InvalidOperationException){}};
  RefreshSnapshot();
  if(Environment.GetCommandLineArgs().Contains("--smoke-test",StringComparer.OrdinalIgnoreCase)){var timer=new System.Windows.Threading.DispatcherTimer{Interval=TimeSpan.FromSeconds(2)};timer.Tick+=(_,_)=>{timer.Stop();Close();};timer.Start();}
 }catch(Exception ex){sim=IntPtr.Zero;Simulator.Handle=IntPtr.Zero;StatusText.Text="Startup failed";MetricsText.Text=ex.GetType().Name+": "+ex.Message;MessageBox.Show("CPUSim could not initialize.\n\n"+ex,"CPUSim startup error",MessageBoxButton.OK,MessageBoxImage.Error);}}
 private void WindowPreset_SelectionChanged(object sender,SelectionChangedEventArgs e){if(!IsLoaded||changingPreset||WindowPreset.SelectedItem is not ComboBoxItem item)return;ApplyPreset(item.Tag?.ToString()??"default");}
 private void ApplyPreset(string preset){if(!IsLoaded)return;changingPreset=true;try{double w=preset=="psp"?480:preset=="android"?412:640;double h=preset=="psp"?272:preset=="android"?915:480;double cw=Math.Max(0,ActualWidth-RootLayout.ActualWidth),ch=Math.Max(0,ActualHeight-RootLayout.ActualHeight),fixedRows=Math.Max(0,RootLayout.ActualHeight-Simulator.ActualHeight);if(preset=="android"){var area=SystemParameters.WorkArea;double maxW=Math.Max(320,area.Width-40-cw),maxH=Math.Max(240,area.Height-40-ch-fixedRows);double scale=Math.Min(1.0,Math.Min(maxW/w,maxH/h));w=Math.Floor(w*scale);h=Math.Floor(h*scale);}Width=w+cw;Height=h+fixedRows+ch;StatusText.Text=preset=="psp"?"PSP viewport preset":preset=="android"?"Android viewport preset (screen-fitted)": "Resizable desktop viewport";}finally{changingPreset=false;}}
 private void QueueSnapshotRefresh(){if(Dispatcher.HasShutdownStarted||Dispatcher.HasShutdownFinished||Interlocked.Exchange(ref refreshQueued,1)!=0)return;try{Dispatcher.BeginInvoke(()=>{try{RefreshSnapshot();}finally{Interlocked.Exchange(ref refreshQueued,0);}});}catch(InvalidOperationException){Interlocked.Exchange(ref refreshQueued,0);}}
 private void RefreshSnapshot(){if(disposed||sim==IntPtr.Zero)return;Native.cpusim_memory(sim,out uint current,out uint peak,out uint limit);Simulator.InvalidateVisual();MetricsText.Text=$"Ticks: {Native.cpusim_ticks(sim)} | Gates: {Native.cpusim_gate_count(sim)} | Wires: {Native.cpusim_wire_count(sim)} | Memory: {current/1048576.0:F1} / {limit/1048576.0:F0} MiB (peak {peak/1048576.0:F1} MiB)";}
 private async void Open_Click(object sender,RoutedEventArgs e){var d=new OpenFileDialog{Filter="CPUSim project (*.cps)|*.cps|All files (*.*)|*.*"};if(d.ShowDialog()==true)try{if(worker==null||!await worker.LoadAsync(d.FileName))MessageBox.Show("Could not load project.");else StatusText.Text=d.FileName;}catch(Exception ex){MessageBox.Show(ex.ToString());}}
 private async void Save_Click(object sender,RoutedEventArgs e){var d=new SaveFileDialog{Filter="CPUSim project (*.cps)|*.cps",DefaultExt=".cps"};if(d.ShowDialog()==true)try{if(worker==null||!await worker.SaveAsync(d.FileName))MessageBox.Show("Could not save project.");else StatusText.Text="Saved "+d.FileName;}catch(Exception ex){MessageBox.Show(ex.ToString());}}
 private void Step_Click(object sender,RoutedEventArgs e)=>worker?.Step();
 private void Run_Click(object sender,RoutedEventArgs e){bool start=RunButton.Content?.ToString()!="Pause";RunButton.Content=start?"Pause":"Run";worker?.SetRunning(start);}
 private void Reset_Click(object sender,RoutedEventArgs e){RunButton.Content="Run";worker?.Reset();StatusText.Text="Simulation reset.";}
 protected override void OnClosed(EventArgs e){if(!disposed){disposed=true;Simulator.Handle=IntPtr.Zero;worker?.Dispose();worker=null;if(sim!=IntPtr.Zero){Native.cpusim_destroy(sim);sim=IntPtr.Zero;}}base.OnClosed(e);}
}
