using System;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace PoliceRadioSetup {
    static class Program {
        [STAThread]
        static void Main(string[] args) {
            Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
            using(var form=new SetupForm(Application.StartupPath)) {
                if(args.Length==2&&args[0]=="--preview") {form.SavePreview(args[1]);return;}
                Application.Run(form);
            }
        }
    }
    sealed class SunsetHeader:Panel {
        protected override void OnPaintBackground(PaintEventArgs e) {
            e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;
            using(var sky=new LinearGradientBrush(ClientRectangle,Color.FromArgb(255,161,192),Color.FromArgb(119,224,216),12f))e.Graphics.FillRectangle(sky,ClientRectangle);
            using(var glow=new SolidBrush(Color.FromArgb(80,255,225,187)))e.Graphics.FillEllipse(glow,Width-225,-52,200,200);
            using(var city=new SolidBrush(Color.FromArgb(55,56,26,76))) {
                for(int n=0;n<9;n++)e.Graphics.FillRectangle(city,Width-310+n*35,Height-22-(n%3)*13,22,42);
            }
            using(var palm=new Pen(Color.FromArgb(170,42,23,61),6)) {
                palm.StartCap=palm.EndCap=LineCap.Round;
                float x=Width-86,y=28;
                e.Graphics.DrawBezier(palm,x+28,Height+12,x+12,100,x+4,62,x,y);
                e.Graphics.DrawBezier(palm,x,y,x-29,y-16,x-61,y-9,x-88,y+12);
                e.Graphics.DrawBezier(palm,x,y,x-31,y-6,x-60,y+10,x-72,y+38);
                e.Graphics.DrawBezier(palm,x,y,x-5,y-28,x-32,y-35,x-54,y-27);
                e.Graphics.DrawBezier(palm,x,y,x+22,y-23,x+54,y-22,x+78,y-4);
                e.Graphics.DrawBezier(palm,x,y,x+35,y-4,x+65,y+13,x+78,y+38);
                e.Graphics.DrawBezier(palm,x,y,x+8,y-23,x+10,y-37,x-2,y-48);
            }
        }
    }
    sealed class ThemeButton:Button {
        bool hover,pressed;
        protected override void OnMouseEnter(EventArgs e){hover=true;Invalidate();base.OnMouseEnter(e);}
        protected override void OnMouseLeave(EventArgs e){hover=pressed=false;Invalidate();base.OnMouseLeave(e);}
        protected override void OnMouseDown(MouseEventArgs e){pressed=true;Invalidate();base.OnMouseDown(e);}
        protected override void OnMouseUp(MouseEventArgs e){pressed=false;Invalidate();base.OnMouseUp(e);}
        protected override void OnPaint(PaintEventArgs e) {
            Color background=Enabled?BackColor:Color.FromArgb(34,27,48);
            using(var fill=new SolidBrush(background))e.Graphics.FillRectangle(fill,ClientRectangle);
            if(Enabled&&(hover||pressed))using(var overlay=new SolidBrush(Color.FromArgb(pressed?35:18,255,255,255)))e.Graphics.FillRectangle(overlay,ClientRectangle);
            using(var border=new Pen(Enabled?FlatAppearance.BorderColor:Color.FromArgb(71,57,86)))e.Graphics.DrawRectangle(border,0,0,Width-1,Height-1);
            TextRenderer.DrawText(e.Graphics,Text,Font,ClientRectangle,Enabled?ForeColor:Color.FromArgb(164,148,184),TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine);
            if(Focused&&Enabled)ControlPaint.DrawFocusRectangle(e.Graphics,Rectangle.Inflate(ClientRectangle,-5,-5),ForeColor,background);
        }
    }
    sealed class SetupForm:Form {
        readonly string rootPackage;
        readonly InstallerEngine engine;
        readonly ComboBox folder=new ComboBox();
        readonly Button browse=new ThemeButton(),install=new ThemeButton(),remove=new ThemeButton(),fixVodka=new ThemeButton(),testSpeaker=new ThemeButton();
        readonly Label status=new Label();
        readonly TextBox details=new TextBox();
        readonly LinkLabel detailToggle=new LinkLabel();
        readonly ProgressBar progress=new ProgressBar();
        readonly Timer refresh=new Timer();
        bool busy,hasResult;
        readonly Color ink=Color.FromArgb(242,234,250),accent=Color.FromArgb(255,116,180);
        readonly Color muted=Color.FromArgb(184,173,204),success=Color.FromArgb(131,233,217),errorColor=Color.FromArgb(255,157,183),warningColor=Color.FromArgb(255,214,128);
        public SetupForm(string packageRoot) {
            rootPackage=packageRoot;
            engine=new InstallerEngine(packageRoot);
            Text="Police Radio DS4 - Setup";StartPosition=FormStartPosition.CenterScreen;
            ClientSize=new Size(760,590);MinimumSize=new Size(700,590);
            AutoScaleMode=AutoScaleMode.Dpi;Font=new Font("Segoe UI",10);
            BackColor=Color.FromArgb(22,18,36);ForeColor=ink;AllowDrop=true;
            var header=new SunsetHeader{Dock=DockStyle.Top,Height=128,Padding=new Padding(24,18,24,16)};
            header.Controls.Add(new Label{Text="OPTIONAL SETUP  /  MANUAL COPY SUPPORTED",Dock=DockStyle.Bottom,Height=25,BackColor=Color.Transparent,ForeColor=Color.FromArgb(47,24,63),Font=new Font("Segoe UI Semibold",9.5f)});
            header.Controls.Add(new Label{Text="POLICE RADIO DS4",Dock=DockStyle.Top,Height=54,BackColor=Color.Transparent,ForeColor=Color.FromArgb(42,21,58),Font=new Font("Impact",30)});
            var body=new Panel{Dock=DockStyle.Fill,AutoScroll=true,Padding=new Padding(24,18,24,12)};
            var table=new TableLayoutPanel{Dock=DockStyle.Top,AutoSize=true,ColumnCount=1,Padding=new Padding(0)};
            table.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));
            AddRow(table,new Label{Text="Choose your game or mod folder",AutoSize=true,Font=new Font("Segoe UI Semibold",12),Margin=new Padding(0,0,0,5)});
            AddRow(table,new Label{Text="Select or drop your LARP, VODKA, or ViceHook mod folder.",AutoSize=true,ForeColor=muted,Margin=new Padding(0,0,0,13)});
            var pathRow=new TableLayoutPanel{Height=42,Dock=DockStyle.Fill,ColumnCount=2,Margin=new Padding(0,0,0,10)};
            pathRow.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));pathRow.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute,112));
            folder.Dock=DockStyle.Fill;folder.Font=new Font("Segoe UI",11);folder.Margin=new Padding(0,6,12,0);folder.TabIndex=0;folder.AccessibleName="Game folder";
            folder.DropDownStyle=ComboBoxStyle.DropDown;folder.FlatStyle=FlatStyle.Flat;
            ConfigureButton(browse,"Browse...",false);browse.Dock=DockStyle.Fill;browse.TabIndex=1;
            pathRow.Controls.Add(folder,0,0);pathRow.Controls.Add(browse,1,0);AddRow(table,pathRow);
            folder.BackColor=Color.FromArgb(39,31,56);folder.ForeColor=ink;
            status.AutoSize=false;status.Height=64;status.Dock=DockStyle.Fill;status.Padding=new Padding(12,10,12,8);status.BackColor=Color.FromArgb(39,31,56);status.Margin=new Padding(0,0,0,12);AddRow(table,status);
            var actions=new TableLayoutPanel{Height=45,Dock=DockStyle.Fill,ColumnCount=2,Margin=new Padding(0,0,0,8)};
            actions.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,50));actions.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,50));
            ConfigureButton(install,"Install mod",true);ConfigureButton(remove,"Remove mod",false);
            install.Dock=remove.Dock=DockStyle.Fill;install.Margin=new Padding(0,0,7,0);remove.Margin=new Padding(7,0,0,0);install.TabIndex=2;remove.TabIndex=3;
            actions.Controls.Add(install,0,0);actions.Controls.Add(remove,1,0);AddRow(table,actions);
            var toolsRow=new TableLayoutPanel{Height=38,Dock=DockStyle.Fill,ColumnCount=2,Margin=new Padding(0,0,0,10)};
            toolsRow.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,50));toolsRow.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,50));
            ConfigureButton(fixVodka,"Fix VODKA xinput1_4.dll",false);ConfigureButton(testSpeaker,"Test DS4 speaker (BT)",false);
            fixVodka.Height=testSpeaker.Height=36;
            fixVodka.Font=testSpeaker.Font=new Font("Segoe UI Semibold",9.5f);
            fixVodka.Dock=testSpeaker.Dock=DockStyle.Fill;fixVodka.Margin=new Padding(0,0,7,0);testSpeaker.Margin=new Padding(7,0,0,0);fixVodka.TabIndex=4;testSpeaker.TabIndex=5;
            toolsRow.Controls.Add(fixVodka,0,0);toolsRow.Controls.Add(testSpeaker,1,0);AddRow(table,toolsRow);
            progress.Dock=DockStyle.Fill;progress.Height=7;progress.Margin=new Padding(0,0,0,10);AddRow(table,progress);
            AddRow(table,new Label{Text="Settings and other mods are preserved. No drivers are installed.",AutoSize=true,ForeColor=muted,Font=new Font("Segoe UI",9),Margin=new Padding(0,0,0,9)});
            detailToggle.Text="Show details";detailToggle.AutoSize=true;detailToggle.LinkColor=success;detailToggle.ActiveLinkColor=accent;detailToggle.TabIndex=6;detailToggle.Margin=new Padding(0,0,0,7);AddRow(table,detailToggle);
            details.Multiline=true;details.ReadOnly=true;details.ScrollBars=ScrollBars.Vertical;details.WordWrap=true;
            details.Height=135;details.Dock=DockStyle.Fill;details.Font=new Font("Consolas",9);details.BackColor=Color.FromArgb(39,31,56);details.ForeColor=ink;details.Visible=false;details.TabStop=true;details.AccessibleName="Operation details";details.Margin=new Padding(0);AddRow(table,details);
            body.Controls.Add(table);
            var footer=new Panel{Dock=DockStyle.Bottom,Height=48,BackColor=Color.FromArgb(32,25,47)};
            var manual=new LinkLabel{Text="Manual copy instructions",AutoSize=true,Location=new Point(24,14),LinkColor=success,ActiveLinkColor=accent,TabIndex=7};
            var guide=new LinkLabel{Text="Installation guide",AutoSize=true,Location=new Point(230,14),LinkColor=success,ActiveLinkColor=accent,TabIndex=8};
            footer.Controls.Add(manual);footer.Controls.Add(guide);
            Controls.Add(body);Controls.Add(footer);Controls.Add(header);
            DragEnter+=delegate(object sender,DragEventArgs e){if(e.Data.GetDataPresent(DataFormats.FileDrop))e.Effect=DragDropEffects.Copy;};
            DragDrop+=delegate(object sender,DragEventArgs e){var items=e.Data.GetData(DataFormats.FileDrop) as string[];if(items!=null&&items.Length>0)folder.Text=items[0];};
            browse.Click+=delegate {
                using(var picker=new FolderBrowserDialog()) {
                    picker.Description="Select the game folder or the folder containing ViceHook.dll";picker.ShowNewFolderButton=false;
                    var inspection=InstallerEngine.Inspect(folder.Text);if(Directory.Exists(inspection.Root))picker.SelectedPath=inspection.Root;
                    if(picker.ShowDialog(this)==DialogResult.OK)folder.Text=picker.SelectedPath;
                }
            };
            folder.TextChanged+=delegate{hasResult=false;RefreshState();};
            folder.SelectedIndexChanged+=delegate{hasResult=false;RefreshState();};
            install.Click+=async delegate {await RunOperation("Install");};
            remove.Click+=async delegate {await RunOperation("Uninstall");};
            fixVodka.Click+=delegate {FixVodkaProxy();};
            testSpeaker.Click+=async delegate {await RunSpeakerTest();};
            detailToggle.LinkClicked+=delegate {details.Visible=!details.Visible;detailToggle.Text=details.Visible?"Hide details":"Show details";};
            manual.LinkClicked+=delegate {MessageBox.Show(this,"1. Close the game.\n2. Copy the contents of this release's mods folder into your actual loader folder.\n3. If settings.json does not exist, copy settings.example.json to settings.json inside PoliceRadioDS4 in that folder.\n\nKeep an existing settings.json when updating.","Manual installation",MessageBoxButtons.OK,MessageBoxIcon.Information);};
            guide.LinkClicked+=delegate {try{Process.Start(new ProcessStartInfo("https://github.com/fabricioply/police-radio-ds4/blob/main/docs/INSTALLATION.md"){UseShellExecute=true});}catch(Exception){ShowStatus("Could not open the guide. Read docs/INSTALLATION.md in this release.",muted);}};
            FormClosing+=delegate(object sender,FormClosingEventArgs close){if(busy&&close.CloseReason==CloseReason.UserClosing){close.Cancel=true;ShowStatus("An operation is still running. Wait for its result before closing.",muted);}};
            PopulateDiscoveredFolders();
            refresh.Interval=1000;refresh.Tick+=delegate{if(!busy)RefreshState();};refresh.Start();
            RefreshState();
        }
        void PopulateDiscoveredFolders() {
            try {
                var discovered=InstallerEngine.DiscoverInstallations(rootPackage);
                foreach(var entry in discovered)folder.Items.Add(entry.Root);
                if(folder.Items.Count>0&&String.IsNullOrWhiteSpace(folder.Text))folder.SelectedIndex=0;
            }catch{}
        }
        static void AddRow(TableLayoutPanel table,Control control) {
            int row=table.RowCount++;table.RowStyles.Add(new RowStyle(SizeType.AutoSize));table.Controls.Add(control,0,row);
        }
        void ConfigureButton(Button button,string text,bool primary) {
            button.Text=text;button.FlatStyle=FlatStyle.Flat;button.FlatAppearance.BorderSize=1;
            button.FlatAppearance.BorderColor=Color.FromArgb(105,80,125);button.BackColor=primary?accent:Color.FromArgb(39,31,56);
            button.ForeColor=primary?Color.FromArgb(39,19,52):ink;button.Font=new Font("Segoe UI Semibold",11);button.Cursor=Cursors.Hand;button.Height=42;
        }
        void ShowStatus(string message,Color color) {status.Text=message;status.ForeColor=color;}
        void RefreshState() {
            var inspection=InstallerEngine.Inspect(folder.Text);
            install.Text=inspection.Installed?"Update mod":"Install mod";
            install.Enabled=!busy&&inspection.Valid&&inspection.HasLoader;remove.Enabled=!busy&&inspection.Valid&&inspection.Installed;
            fixVodka.Enabled=!busy&&!String.IsNullOrEmpty(inspection.VodkaXInputConflictPath);
            testSpeaker.Enabled=!busy;
            browse.Enabled=folder.Enabled=!busy;
            if(!hasResult&&!busy) {
                if(!String.IsNullOrEmpty(inspection.Warning))ShowStatus(inspection.Message+Environment.NewLine+inspection.Warning,warningColor);
                else ShowStatus(inspection.Message,inspection.Valid?success:muted);
            }
        }
        void FixVodkaProxy() {
            var inspection=InstallerEngine.Inspect(folder.Text);
            if(String.IsNullOrEmpty(inspection.VodkaXInputConflictPath))return;
            var confirm=MessageBox.Show(this,"Rename conflicting proxy to .bak?\n\n"+inspection.VodkaXInputConflictPath+"\n\nVODKA loads mods\\ViceHook.dll natively and does not need xinput1_4.dll.",
                "Fix VODKA xinput1_4.dll conflict",MessageBoxButtons.YesNo,MessageBoxIcon.Question);
            if(confirm!=DialogResult.Yes)return;
            try {
                string backup=InstallerEngine.DisableVodkaXInputProxy(inspection.VodkaXInputConflictPath);
                hasResult=true;details.AppendText("Renamed conflicting proxy to: "+backup+Environment.NewLine);
                ShowStatus("Renamed conflicting xinput1_4.dll to .bak.",success);
            }catch(Exception error){
                hasResult=true;details.AppendText(error.Message+Environment.NewLine);details.Visible=true;detailToggle.Text="Hide details";
                ShowStatus("Could not rename xinput1_4.dll (close VODKA first).",errorColor);
            }finally{RefreshState();}
        }
        void AppendLog(string line) {
            if(IsDisposed||!IsHandleCreated)return;
            try{BeginInvoke(new Action(delegate{if(!IsDisposed)details.AppendText(line+Environment.NewLine);}));}catch(InvalidOperationException){}
        }
        async Task RunSpeakerTest() {
            if(busy)return;
            busy=true;hasResult=false;details.Clear();RefreshState();progress.Style=ProgressBarStyle.Marquee;progress.MarqueeAnimationSpeed=25;
            ShowStatus("Sending test tone to Bluetooth DS4 speaker...",muted);
            try {
                var result=await Task.Run(delegate{return engine.RunSpeakerTest(AppendLog);});
                hasResult=true;
                if(result.ExitCode==0){progress.Style=ProgressBarStyle.Continuous;progress.Value=100;ShowStatus("DS4 speaker test tone sent! Did you hear the beep?",success);}
                else{ShowStatus("Speaker test did not complete. Check the details below.",errorColor);details.Visible=true;detailToggle.Text="Hide details";progress.Value=0;}
            }catch(Exception error){hasResult=true;details.AppendText(error.Message+Environment.NewLine);details.Visible=true;detailToggle.Text="Hide details";ShowStatus(error.Message,errorColor);}
            finally{busy=false;progress.Style=ProgressBarStyle.Continuous;RefreshState();}
        }
        async Task RunOperation(string operation) {
            var inspection=InstallerEngine.Inspect(folder.Text);if(!inspection.Valid||busy)return;
            busy=true;hasResult=false;details.Clear();RefreshState();progress.Style=ProgressBarStyle.Marquee;progress.MarqueeAnimationSpeed=25;
            ShowStatus(operation=="Install"?"Installing... Your existing settings will be kept.":"Removing the mod... Your settings will be kept.",muted);
            try {
                var result=await Task.Run(delegate{return engine.Run(operation,inspection.ModDirectory,AppendLog);});
                hasResult=true;
                if(result.ExitCode==0){
                    progress.Style=ProgressBarStyle.Continuous;progress.Value=100;
                    if(operation=="Install"&&result.Output.IndexOf("WARNING:",StringComparison.OrdinalIgnoreCase)>=0){
                        details.Visible=true;detailToggle.Text="Hide details";
                        ShowStatus("Installed with warning — see details below.",warningColor);
                    } else {
                        ShowStatus(operation=="Install"?"Installed. Start the game and press Home for settings.":"Mod removed. Your settings and backups were kept.",success);
                    }
                }
                else{ShowStatus("The operation failed. Check the details below, then try again.",errorColor);details.Visible=true;detailToggle.Text="Hide details";progress.Value=0;}
            }catch(Exception error){hasResult=true;details.AppendText(error.Message+Environment.NewLine);details.Visible=true;detailToggle.Text="Hide details";ShowStatus(error.Message,errorColor);}
            finally{busy=false;progress.Style=ProgressBarStyle.Continuous;RefreshState();}
        }
        public void SavePreview(string file) {
            refresh.Stop();folder.Text=@"D:\Games\YourRecomp";
            hasResult=true;ShowStatus("Game folder found. Ready to install.",success);install.Enabled=true;remove.Enabled=false;fixVodka.Enabled=false;
            // Render only this synthetic form; never capture the user's desktop.
            ShowInTaskbar=false;StartPosition=FormStartPosition.Manual;Location=new Point(-32000,-32000);Opacity=0;
            Show();PerformLayout();Application.DoEvents();
            using(var image=new Bitmap(Width,Height)){DrawToBitmap(image,new Rectangle(0,0,Width,Height));image.Save(file,System.Drawing.Imaging.ImageFormat.Png);}
            Hide();
        }
        protected override void Dispose(bool disposing){if(disposing)refresh.Dispose();base.Dispose(disposing);}
    }
}
