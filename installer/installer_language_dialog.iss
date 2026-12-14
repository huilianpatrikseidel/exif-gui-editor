// ==============================================================================
// EXIF GUI Editor - Fluent Dark Language Selection Modal
// ==============================================================================

var
  LangPickerForm: TSetupForm;
  LangTitleLbl, LangSubLbl: TLabel;
  LangCardPT, LangCardEN: TPanel;
  LangCardPTLbl, LangCardENLbl: TLabel;
  LangCardPTSub, LangCardENSub: TLabel;
  LangBtnConfirm, LangBtnCancel: TPanel;
  LangBtnConfirmLbl, LangBtnCancelLbl: TLabel;
  SelectedLangChoice: String;
  LangHoverTimerId: UINT_PTR;

procedure LangCardPTClick(Sender: TObject);
begin
  SelectedLangChoice := 'brazilianportuguese';
  if LangCardPT <> nil then LangCardPT.Color := COLOR_STAGE_ACTIVE_BG;
  if LangCardEN <> nil then LangCardEN.Color := COLOR_CARD_SURFACE;
  if LangPickerForm <> nil then LangPickerForm.Caption := 'Selecionar Idioma';
  if LangTitleLbl <> nil then LangTitleLbl.Caption := 'Selecionar Idioma';
  if LangSubLbl <> nil then LangSubLbl.Caption := 'Escolha o idioma de sua preferência para a instalação:';
  if LangBtnConfirmLbl <> nil then LangBtnConfirmLbl.Caption := 'Continuar';
  if LangBtnCancelLbl <> nil then LangBtnCancelLbl.Caption := 'Cancelar';
end;

procedure LangCardENClick(Sender: TObject);
begin
  SelectedLangChoice := 'english';
  if LangCardEN <> nil then LangCardEN.Color := COLOR_STAGE_ACTIVE_BG;
  if LangCardPT <> nil then LangCardPT.Color := COLOR_CARD_SURFACE;
  if LangPickerForm <> nil then LangPickerForm.Caption := 'Select Language';
  if LangTitleLbl <> nil then LangTitleLbl.Caption := 'Select Language';
  if LangSubLbl <> nil then LangSubLbl.Caption := 'Choose your preferred installation language:';
  if LangBtnConfirmLbl <> nil then LangBtnConfirmLbl.Caption := 'Continue';
  if LangBtnCancelLbl <> nil then LangBtnCancelLbl.Caption := 'Cancel';
end;

procedure LangConfirmClick(Sender: TObject);
begin
  ModalDialogOutcome := mrYes;
  if LangPickerForm <> nil then
    LangPickerForm.Close;
end;

procedure LangCancelClick(Sender: TObject);
begin
  ModalDialogOutcome := mrCancel;
  if LangPickerForm <> nil then
    LangPickerForm.Close;
end;

procedure OnLangModalHoverTick(hwnd: HWND; uMsg: UINT; idEvent: UINT_PTR; dwTime: DWORD);
begin
  if (LangPickerForm = nil) or (LangHoverTimerId = 0) then Exit;
  try
    CheckControlHover(LangBtnConfirm, LangBtnConfirmLbl, COLOR_PRIMARY_HOVER, COLOR_PRIMARY_ACCENT);
    CheckControlHover(LangBtnCancel, LangBtnCancelLbl, COLOR_SEC_HOVER, COLOR_SEC_BTN);
    if SelectedLangChoice <> 'brazilianportuguese' then
      CheckControlHover(LangCardPT, nil, COLOR_STAGE_ACTIVE_BG, COLOR_CARD_SURFACE);
    if SelectedLangChoice <> 'english' then
      CheckControlHover(LangCardEN, nil, COLOR_STAGE_ACTIVE_BG, COLOR_CARD_SURFACE);
  except
  end;
end;

function ShowLanguagePickerModal(var OutLanguage: String): Boolean;
var
  MForm: TSetupForm;
  BorderPanel, CardPanel: TPanel;
  TitleLbl, SubLbl: TLabel;
  BtnConfirm, BtnCancel: TPanel;
  BtnConfirmLbl, BtnCancelLbl: TLabel;
  ModalIconImg: TBitmapImage;
  IconPath: String;
  ModalWidth, ModalHeight: Integer;
  IsSysPT: Boolean;
begin
  Result := False;
  ModalWidth := ScaleX(500);
  ModalHeight := ScaleY(320);

  IsSysPT := IsSystemPortuguese();
  if IsSysPT then
    SelectedLangChoice := 'brazilianportuguese'
  else
    SelectedLangChoice := 'english';

  MForm := CreateFluentModalBase(ModalWidth, ModalHeight, 8, BorderPanel, CardPanel);
  LangPickerForm := MForm;
  ModalDialogOutcome := mrCancel;
  try
    if IsSysPT then
      MForm.Caption := 'Selecionar Idioma'
    else
      MForm.Caption := 'Select Language';

    // App Icon in Modal Header
    try
      ExtractTemporaryFile('app_icon_modal_48.bmp');
      IconPath := ExpandConstant('{tmp}\app_icon_modal_48.bmp');
      if FileExists(IconPath) then
      begin
        ModalIconImg := TBitmapImage.Create(MForm);
        ModalIconImg.Parent := CardPanel;
        ModalIconImg.SetBounds(ScaleX(28), ScaleY(22), ScaleX(48), ScaleY(48));
        ModalIconImg.Bitmap.LoadFromFile(IconPath);
      end;
    except
    end;

    // Title
    TitleLbl := TLabel.Create(MForm);
    LangTitleLbl := TitleLbl;
    TitleLbl.Parent := CardPanel;
    TitleLbl.SetBounds(ScaleX(88), ScaleY(22), ModalWidth - ScaleX(116), ScaleY(26));
    if IsSysPT then
      TitleLbl.Caption := 'Selecionar Idioma'
    else
      TitleLbl.Caption := 'Select Language';
    TitleLbl.Font.Name := FONT_FAMILY;
    TitleLbl.Font.Size := 12;
    TitleLbl.Font.Style := [fsBold];
    TitleLbl.Font.Color := COLOR_TEXT_PRIMARY;
    TitleLbl.Transparent := True;

    // Subtitle
    SubLbl := TLabel.Create(MForm);
    LangSubLbl := SubLbl;
    SubLbl.Parent := CardPanel;
    SubLbl.SetBounds(ScaleX(88), ScaleY(50), ModalWidth - ScaleX(116), ScaleY(20));
    if IsSysPT then
      SubLbl.Caption := 'Escolha o idioma de sua preferência para a instalação:'
    else
      SubLbl.Caption := 'Choose your preferred installation language:';
    SubLbl.Font.Name := FONT_FAMILY;
    SubLbl.Font.Size := 9;
    SubLbl.Font.Color := COLOR_TEXT_SECONDARY;
    SubLbl.Transparent := True;

    // Card Option 1: Portuguese
    LangCardPT := TPanel.Create(MForm);
    LangCardPT.Parent := CardPanel;
    LangCardPT.SetBounds(ScaleX(28), ScaleY(86), ModalWidth - ScaleX(56), ScaleY(62));
    LangCardPT.ParentBackground := False;
    LangCardPT.ParentColor := False;
    if IsSysPT then
      LangCardPT.Color := COLOR_STAGE_ACTIVE_BG
    else
      LangCardPT.Color := COLOR_CARD_SURFACE;
    LangCardPT.BevelOuter := bvNone;
    LangCardPT.Cursor := crHand;
    LangCardPT.OnClick := @LangCardPTClick;
    ApplyControlRoundedCorners(LangCardPT, 6);

    LangCardPTLbl := TLabel.Create(MForm);
    LangCardPTLbl.Parent := LangCardPT;
    LangCardPTLbl.SetBounds(ScaleX(20), ScaleY(12), ScaleX(380), ScaleY(20));
    LangCardPTLbl.Caption := 'Português (Brasil)';
    LangCardPTLbl.Font.Name := FONT_FAMILY;
    LangCardPTLbl.Font.Size := 11;
    LangCardPTLbl.Font.Style := [fsBold];
    LangCardPTLbl.Font.Color := COLOR_TEXT_PRIMARY;
    LangCardPTLbl.Cursor := crHand;
    LangCardPTLbl.Transparent := True;
    LangCardPTLbl.OnClick := @LangCardPTClick;

    LangCardPTSub := TLabel.Create(MForm);
    LangCardPTSub.Parent := LangCardPT;
    LangCardPTSub.SetBounds(ScaleX(20), ScaleY(34), ScaleX(380), ScaleY(18));
    LangCardPTSub.Caption := 'Instalar o aplicativo em Português do Brasil';
    LangCardPTSub.Font.Name := FONT_FAMILY;
    LangCardPTSub.Font.Size := 9;
    LangCardPTSub.Font.Color := COLOR_TEXT_SECONDARY;
    LangCardPTSub.Cursor := crHand;
    LangCardPTSub.Transparent := True;
    LangCardPTSub.OnClick := @LangCardPTClick;

    // Card Option 2: English
    LangCardEN := TPanel.Create(MForm);
    LangCardEN.Parent := CardPanel;
    LangCardEN.SetBounds(ScaleX(28), ScaleY(156), ModalWidth - ScaleX(56), ScaleY(62));
    LangCardEN.ParentBackground := False;
    LangCardEN.ParentColor := False;
    if IsSysPT then
      LangCardEN.Color := COLOR_CARD_SURFACE
    else
      LangCardEN.Color := COLOR_STAGE_ACTIVE_BG;
    LangCardEN.BevelOuter := bvNone;
    LangCardEN.Cursor := crHand;
    LangCardEN.OnClick := @LangCardENClick;
    ApplyControlRoundedCorners(LangCardEN, 6);

    LangCardENLbl := TLabel.Create(MForm);
    LangCardENLbl.Parent := LangCardEN;
    LangCardENLbl.SetBounds(ScaleX(20), ScaleY(12), ScaleX(380), ScaleY(20));
    LangCardENLbl.Caption := 'English (United States)';
    LangCardENLbl.Font.Name := FONT_FAMILY;
    LangCardENLbl.Font.Size := 11;
    LangCardENLbl.Font.Style := [fsBold];
    LangCardENLbl.Font.Color := COLOR_TEXT_PRIMARY;
    LangCardENLbl.Cursor := crHand;
    LangCardENLbl.Transparent := True;
    LangCardENLbl.OnClick := @LangCardENClick;

    LangCardENSub := TLabel.Create(MForm);
    LangCardENSub.Parent := LangCardEN;
    LangCardENSub.SetBounds(ScaleX(20), ScaleY(34), ScaleX(380), ScaleY(18));
    LangCardENSub.Caption := 'Install the application in English';
    LangCardENSub.Font.Name := FONT_FAMILY;
    LangCardENSub.Font.Size := 9;
    LangCardENSub.Font.Color := COLOR_TEXT_SECONDARY;
    LangCardENSub.Cursor := crHand;
    LangCardENSub.Transparent := True;
    LangCardENSub.OnClick := @LangCardENClick;

    // Primary Button [Continuar / Continue]
    BtnConfirm := TPanel.Create(MForm);
    BtnConfirm.Parent := CardPanel;
    BtnConfirm.SetBounds(CardPanel.Width - ScaleX(28) - ScaleX(150), CardPanel.Height - ScaleY(20) - ScaleY(36), ScaleX(150), ScaleY(36));
    BtnConfirm.ParentBackground := False;
    BtnConfirm.ParentColor := False;
    BtnConfirm.Color := COLOR_PRIMARY_ACCENT;
    BtnConfirm.BevelOuter := bvNone;
    BtnConfirm.Cursor := crHand;
    BtnConfirm.OnClick := @LangConfirmClick;

    BtnConfirmLbl := TLabel.Create(MForm);
    BtnConfirmLbl.Parent := BtnConfirm;
    BtnConfirmLbl.Alignment := taCenter;
    BtnConfirmLbl.AutoSize := False;
    BtnConfirmLbl.SetBounds(0, ScaleY(8), BtnConfirm.Width, ScaleY(20));
    if IsSysPT then
      BtnConfirmLbl.Caption := 'Continuar'
    else
      BtnConfirmLbl.Caption := 'Continue';
    BtnConfirmLbl.Font.Name := FONT_FAMILY;
    BtnConfirmLbl.Font.Size := 10;
    BtnConfirmLbl.Font.Style := [fsBold];
    BtnConfirmLbl.Font.Color := COLOR_TEXT_PRIMARY;
    BtnConfirmLbl.Cursor := crHand;
    BtnConfirmLbl.Transparent := True;
    BtnConfirmLbl.OnClick := @LangConfirmClick;

    ApplyControlRoundedCorners(BtnConfirm, UI_BTN_RADIUS);

    // Secondary Button [Cancelar / Cancel]
    BtnCancel := TPanel.Create(MForm);
    BtnCancel.Parent := CardPanel;
    BtnCancel.SetBounds(BtnConfirm.Left - ScaleX(12) - ScaleX(120), BtnConfirm.Top, ScaleX(120), ScaleY(36));
    BtnCancel.ParentBackground := False;
    BtnCancel.ParentColor := False;
    BtnCancel.Color := COLOR_SEC_BTN;
    BtnCancel.BevelOuter := bvNone;
    BtnCancel.Cursor := crHand;
    BtnCancel.OnClick := @LangCancelClick;

    BtnCancelLbl := TLabel.Create(MForm);
    BtnCancelLbl.Parent := BtnCancel;
    BtnCancelLbl.Alignment := taCenter;
    BtnCancelLbl.AutoSize := False;
    BtnCancelLbl.SetBounds(0, ScaleY(8), BtnCancel.Width, ScaleY(20));
    if IsSysPT then
      BtnCancelLbl.Caption := 'Cancelar'
    else
      BtnCancelLbl.Caption := 'Cancel';
    BtnCancelLbl.Font.Name := FONT_FAMILY;
    BtnCancelLbl.Font.Size := 10;
    BtnCancelLbl.Font.Color := COLOR_TEXT_PRIMARY;
    BtnCancelLbl.Cursor := crHand;
    BtnCancelLbl.Transparent := True;
    BtnCancelLbl.OnClick := @LangCancelClick;

    ApplyControlRoundedCorners(BtnCancel, UI_BTN_RADIUS);

    LangBtnConfirm := BtnConfirm;
    LangBtnConfirmLbl := BtnConfirmLbl;
    LangBtnCancel := BtnCancel;
    LangBtnCancelLbl := BtnCancelLbl;

    AttachModalKeyHandlers(MForm, @LangConfirmClick, @LangCancelClick);

    LangHoverTimerId := SetTimer(0, 0, 40, CreateCallback(@OnLangModalHoverTick));
    MForm.ShowModal();
    if ModalDialogOutcome = mrYes then
    begin
      OutLanguage := SelectedLangChoice;
      Result := True;
    end;
  finally
    if LangHoverTimerId <> 0 then
    begin
      KillTimer(0, LangHoverTimerId);
      LangHoverTimerId := 0;
    end;
    LangPickerForm := nil;
    LangTitleLbl := nil;
    LangSubLbl := nil;
    LangCardPT := nil;
    LangCardEN := nil;
    LangBtnConfirm := nil;
    LangBtnConfirmLbl := nil;
    LangBtnCancel := nil;
    LangBtnCancelLbl := nil;
    MForm.Free();
  end;
end;
