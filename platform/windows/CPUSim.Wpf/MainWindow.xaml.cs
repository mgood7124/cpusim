using Microsoft.Win32;
using System.Windows;
using System.Windows.Threading;
namespace CPUSim;
public partial class MainWindow : Window {
 readonly IntPtr sim;
 readonly DispatcherTimer timer=new(){Interval=TimeSpan.FromMilliseconds(16)};
 public MainWindow(){
  InitializeComponent(); sim=Native.cpusim_create();
  if(sim==IntPtr.Zero){MessageBox.Show("Could not allocate simulator state.");Close();return;}
  Simulator.Handle=sim; timer.Tick+=(_,_)=>{if(Native.cpusim_step(sim)==0){timer.Stop();RunButton.Content="Run";}Refresh();};
  Refresh();
 }
 void Refresh(){Simulator.InvalidateVisual();MetricsText.Text=$"Ticks: {Native.cpusim_ticks(sim)} | Gates: {Native.cpusim_gate_count(sim)} | Wires: {Native.cpusim_wire_count(sim)}";}
 void Open_Click(object sender,RoutedEventArgs e){var d=new OpenFileDialog{Filter="CPUSim project (*.cps)|*.cps|All files (*.*)|*.*"};if(d.ShowDialog()==true){if(Native.cpusim_load(sim,d.FileName)==0)MessageBox.Show("Could not load project.");else{StatusText.Text=d.FileName;Refresh();}}}
 void Save_Click(object sender,RoutedEventArgs e){var d=new SaveFileDialog{Filter="CPUSim project (*.cps)|*.cps",DefaultExt=".cps"};if(d.ShowDialog()==true){if(Native.cpusim_save(sim,d.FileName)==0)MessageBox.Show("Could not save project.");else StatusText.Text="Saved "+d.FileName;}}
 void Step_Click(object sender,RoutedEventArgs e){if(Native.cpusim_step(sim)==0)StatusText.Text="Simulation stopped.";Refresh();}
 void Run_Click(object sender,RoutedEventArgs e){if(timer.IsEnabled){timer.Stop();RunButton.Content="Run";}else{timer.Start();RunButton.Content="Pause";}}
 void Reset_Click(object sender,RoutedEventArgs e){timer.Stop();RunButton.Content="Run";Native.cpusim_reset(sim);Refresh();}
 protected override void OnClosed(EventArgs e){timer.Stop();Native.cpusim_destroy(sim);base.OnClosed(e);}
}
