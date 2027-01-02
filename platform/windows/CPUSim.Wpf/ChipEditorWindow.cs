using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;

namespace CPUSim;

internal sealed class ChipEditorWindow : Window
{
    private readonly IntPtr handle;
    private readonly SimulatorWorker worker;
    private readonly SimulatorView view;
    private readonly TextBox chipName;
    private readonly TextBlock status;
    private bool disposed,committed;

    public ChipEditorWindow(IntPtr parent,int selectedGate)
    {
        Title="Custom Chip Editor";Width=760;Height=520;MinWidth=360;MinHeight=280;
        Background=new SolidColorBrush(Color.FromRgb(21,26,33));Foreground=Brushes.White;
        WindowStartupLocation=WindowStartupLocation.CenterOwner;
        handle=Native.cpusim_chip_editor_create(parent,selectedGate);
        if(handle==IntPtr.Zero)throw new InvalidOperationException("Could not open this custom-chip definition.");
        view=new SimulatorView{Handle=handle};
        worker=new SimulatorWorker(handle);
        worker.SnapshotReady+=()=>{if(!Dispatcher.HasShutdownStarted)Dispatcher.BeginInvoke(()=>view.InvalidateVisual());};
        var root=new DockPanel();
        var toolbar=new WrapPanel{Background=new SolidColorBrush(Color.FromRgb(32,38,48)),Margin=new Thickness(0),VerticalAlignment=VerticalAlignment.Center};
        chipName=new TextBox{Text="Nested chip",Width=120,Margin=new Thickness(5),Padding=new Thickness(5)};
        toolbar.Children.Add(chipName);
        AddToolbarButton(toolbar,"Wire A",()=>Connect(0));
        AddToolbarButton(toolbar,"Wire B",()=>Connect(1));
        AddToolbarButton(toolbar,"Create nested chip",CreateNestedChip);
        AddToolbarButton(toolbar,"Save definition",Save);
        AddToolbarButton(toolbar,"Cancel",Close);
        DockPanel.SetDock(toolbar,Dock.Top);root.Children.Add(toolbar);
        var body=new Grid();body.ColumnDefinitions.Add(new ColumnDefinition{Width=new GridLength(120)});body.ColumnDefinitions.Add(new ColumnDefinition{Width=new GridLength(1,GridUnitType.Star)});
        var palette=new StackPanel();ComponentLibrary.Populate(palette,AddComponent);
        var scroll=new ScrollViewer{Content=palette,VerticalScrollBarVisibility=ScrollBarVisibility.Auto,Background=new SolidColorBrush(Color.FromRgb(32,42,53))};
        body.Children.Add(scroll);Grid.SetColumn(view,1);body.Children.Add(view);root.Children.Add(body);
        status=new TextBlock{Text="Edit the chip definition. Input and output pins are fixed.",Margin=new Thickness(8),Foreground=new SolidColorBrush(Color.FromRgb(170,190,210))};
        DockPanel.SetDock(status,Dock.Bottom);root.Children.Add(status);
        Content=root;
        view.SelectionChanged+=ids=>status.Text=ids.Length+" gate(s) selected. Ctrl-click or drag to multi-select.";
    }

    private void AddToolbarButton(Panel panel,string label,Action action)
    {
        var button=new Button{Content=label,Margin=new Thickness(3),Padding=new Thickness(8,5,8,5)};
        button.Click+=(_,_)=>action();panel.Children.Add(button);
    }
    private void AddComponent(ComponentDescriptor component)
    {
        var p=view.GatePositionAtViewportCenter;
        worker.AddGate(component.Type,(int)p.X,(int)p.Y,component.Name);
        status.Text="Added "+component.Name+".";
    }
    private int[] Selection=>view.SelectedGates;
    private void Connect(int input)
    {
        var ids=Selection;if(ids.Length!=2){status.Text="Select source first and destination second.";return;}
        worker.Connect(ids[0],ids[1],input);status.Text="Wire operation queued.";
    }
    private async void CreateNestedChip()
    {
        var ids=Selection;if(ids.Length==0){status.Text="Select a connected component first.";return;}
        var p=view.GatePositionAtViewportCenter;
        try{int outputs=await worker.CreateChipAsync(ids,(int)p.X,(int)p.Y,chipName.Text.Trim());status.Text=outputs>0?"Nested chip created.":"Selection is not a valid combinational component.";}
        catch(Exception ex){status.Text=ex.Message;}
    }
    private async void Save()
    {
        try{if(!await worker.CommitChipEditorAsync()){status.Text="The edited chip could not be committed. Input/output pin counts must remain unchanged.";return;}committed=true;Close();}
        catch(Exception ex){status.Text="Commit failed: "+ex.Message;}
    }
    protected override void OnClosed(EventArgs e)
    {
        if(!disposed){disposed=true;worker.Dispose();Native.cpusim_destroy(handle);}
        base.OnClosed(e);
    }
}
