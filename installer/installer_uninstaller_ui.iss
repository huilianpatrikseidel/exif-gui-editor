// ==============================================================================
// EXIF GUI Editor - Fluent Dark Uninstaller UI & Lifecycle Engine
// ==============================================================================

var
  UninstHoverTimerId: UINT_PTR;
  UninstDragLabel: TLabel;
  UninstMinBtnPanel, UninstCloseBtnPanel: TPanel;
  UninstMinBtnLabel, UninstCloseBtnLabel: TLabel;
  FluentUninstTrack: TPanel;
  FluentUninstFill: TPanel;
  UninstCustomCancelBtn: TPanel;
  UninstCustomCancelLabel: TLabel;

// --- Window Dragging & Titlebar Actions ---

procedure UninstTitleBarMouseDown(Sender: TObject; Button: TMouseButton; Shift: TShiftState; X, Y: Integer);
begin
  if Button = mbLeft then
  begin
    ReleaseCapture();
    SendMessage(UninstallProgressForm.Handle, $0112, $F012, 0);
  end;
end;

procedure UninstCancelClick(Sender: TObject);
begin
  SendMessage(UninstallProgressForm.CancelButton.Handle, BM_CLICK, 0, 0);
end;

procedure UninstMinClick(Sender: TObject);
begin
  SendMessage(UninstallProgressForm.Handle, WM_SYSCOMMAND, SC_MINIMIZE, 0);
end;

procedure UninstCloseClick(Sender: TObject);
begin
  SendMessage(UninstallProgressForm.CancelButton.Handle, BM_CLICK, 0, 0);
end;

// --- Hover & Progress Animation Tick ---

procedure OnUninstHoverTimerTick(hwnd: HWND; uMsg: UINT; idEvent: UINT_PTR; dwTime: DWORD);
var
  NewW: Integer;
begin
  if (UninstallProgressForm = nil) or (UninstHoverTimerId = 0) then Exit;
  try
    CheckControlHover(UninstCloseBtnPanel, UninstCloseBtnLabel, COLOR_CLOSE_HOVER, COLOR_CANVAS_BG);
    CheckControlHover(UninstMinBtnPanel, UninstMinBtnLabel, COLOR_MIN_HOVER, COLOR_CANVAS_BG);
    CheckControlHover(UninstCustomCancelBtn, UninstCustomCancelLabel, COLOR_SEC_HOVER, COLOR_SEC_BTN);

    if (FluentUninstTrack <> nil) and (FluentUninstFill <> nil) and (UninstallProgressForm.ProgressBar <> nil) then
    begin
      if UninstallProgressForm.ProgressBar.Max > 0 then
      begin
        NewW := (UninstallProgressForm.ProgressBar.Position * FluentUninstTrack.Width) / UninstallProgressForm.ProgressBar.Max;
        if NewW < 0 then NewW := 0;
        if NewW > FluentUninstTrack.Width then NewW := FluentUninstTrack.Width;
        FluentUninstFill.Width := NewW;
        if NewW > 6 then
          ApplyControlRoundedCorners(FluentUninstFill, 3);
      end;
    end;
  except
  end;
end;

// --- Uninstaller Form Builder ---

procedure BuildUninstallFluentUI();
var
  UninstW, UninstH: Integer;
  IsPT: Boolean;
  UninstTitleLbl, UninstSubLbl: TLabel;
begin
  IsPT := (ActiveLanguage = 'brazilianportuguese');
  UninstW := ScaleX(640);
  UninstH := ScaleY(360);

  ApplyWindowModernStyling(UninstallProgressForm, UninstW, UninstH, 10);
  UninstallProgressForm.Color := COLOR_CANVAS_BG;
  UninstallProgressForm.Position := poScreenCenter;

  if UninstallProgressForm.InnerPage <> nil then
    UninstallProgressForm.InnerPage.Color := COLOR_CANVAS_BG;
  if UninstallProgressForm.MainPanel <> nil then
    UninstallProgressForm.MainPanel.Visible := False;
  if UninstallProgressForm.Bevel <> nil then
    UninstallProgressForm.Bevel.Visible := False;
  if UninstallProgressForm.Bevel1 <> nil then
    UninstallProgressForm.Bevel1.Visible := False;

  // 1. Fluent Seamless Caption Buttons
  CreateFluentCaptionButtons(UninstallProgressForm, @UninstMinClick, @UninstCloseClick,
    UninstMinBtnPanel, UninstCloseBtnPanel, UninstMinBtnLabel, UninstCloseBtnLabel);

  // Top Area Drag Support
  UninstDragLabel := TLabel.Create(UninstallProgressForm);
  UninstDragLabel.Parent := UninstallProgressForm;
  UninstDragLabel.SetBounds(0, 0, UninstW - ScaleX(96), ScaleY(40));
  UninstDragLabel.Transparent := True;
  UninstDragLabel.Caption := '';
  UninstDragLabel.OnMouseDown := @UninstTitleBarMouseDown;

  // 2. Uninstaller Descriptive Header Labels
  UninstTitleLbl := TLabel.Create(UninstallProgressForm);
  UninstTitleLbl.Parent := UninstallProgressForm;
  UninstTitleLbl.SetBounds(ScaleX(32), ScaleY(36), UninstW - ScaleX(130), ScaleY(28));
  UninstTitleLbl.Font.Name := FONT_FAMILY;
  UninstTitleLbl.Font.Size := 16;
  UninstTitleLbl.Font.Style := [fsBold];
  UninstTitleLbl.Font.Color := COLOR_TEXT_PRIMARY;
  UninstTitleLbl.Transparent := True;
  UninstTitleLbl.OnMouseDown := @UninstTitleBarMouseDown;
  if IsPT then UninstTitleLbl.Caption := 'Desinstalando o EXIF GUI Editor'
  else UninstTitleLbl.Caption := 'Uninstalling EXIF GUI Editor';
  UninstTitleLbl.BringToFront;

  UninstSubLbl := TLabel.Create(UninstallProgressForm);
  UninstSubLbl.Parent := UninstallProgressForm;
  UninstSubLbl.SetBounds(ScaleX(32), ScaleY(68), UninstW - ScaleX(64), ScaleY(24));
  UninstSubLbl.Font.Name := FONT_FAMILY;
  UninstSubLbl.Font.Size := 10;
  UninstSubLbl.Font.Color := COLOR_TEXT_SECONDARY;
  UninstSubLbl.Transparent := True;
  UninstSubLbl.OnMouseDown := @UninstTitleBarMouseDown;
  if IsPT then UninstSubLbl.Caption := 'Por favor, aguarde enquanto os arquivos são removidos do seu computador...'
  else UninstSubLbl.Caption := 'Please wait while files are being removed from your computer...';
  UninstSubLbl.BringToFront;

  UninstallProgressForm.StatusLabel.Parent := UninstallProgressForm;
  UninstallProgressForm.StatusLabel.Font.Name := FONT_FAMILY;
  UninstallProgressForm.StatusLabel.Font.Size := 10;
  UninstallProgressForm.StatusLabel.Font.Color := COLOR_TEXT_PRIMARY;
  UninstallProgressForm.StatusLabel.SetBounds(ScaleX(32), ScaleY(120), UninstW - ScaleX(64), ScaleY(24));

  // Hide default Win32 progress bar
  UninstallProgressForm.ProgressBar.Visible := False;

  // 3. Custom Fluent Progress Bar Component
  CreateFluentProgressBar(UninstallProgressForm, ScaleX(32), ScaleY(152), UninstW - ScaleX(64), ScaleY(8),
    FluentUninstTrack, FluentUninstFill);

  // Hide default Cancel button
  UninstallProgressForm.CancelButton.Left := -1000;

  // 4. Custom Modern Cancel Button Component
  if IsPT then
    CreateFluentButton(UninstallProgressForm, UninstW - ScaleX(28) - ScaleX(110), UninstH - ScaleY(52), ScaleX(110), ScaleY(UI_BTN_HEIGHT),
      'Cancelar', False, @UninstCancelClick, UninstCustomCancelBtn, UninstCustomCancelLabel)
  else
    CreateFluentButton(UninstallProgressForm, UninstW - ScaleX(28) - ScaleX(110), UninstH - ScaleY(52), ScaleX(110), ScaleY(UI_BTN_HEIGHT),
      'Cancel', False, @UninstCancelClick, UninstCustomCancelBtn, UninstCustomCancelLabel);

  UninstHoverTimerId := SetTimer(0, 0, 40, CreateCallback(@OnUninstHoverTimerTick));
end;

procedure CleanUpUninstallFluentUI();
begin
  if UninstHoverTimerId <> 0 then
  begin
    KillTimer(0, UninstHoverTimerId);
    UninstHoverTimerId := 0;
  end;
end;
