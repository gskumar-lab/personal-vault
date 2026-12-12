Name:           personal-vault
Version:        0.1.4
Release:        1%{?dist}
Summary:        Unlock encrypted gocryptfs vaults from the desktop

License:        MIT
URL:            https://github.com/gskumar-lab/personal-vault
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  gcc-c++
BuildRequires:  make
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-qtdeclarative-devel
BuildRequires:  qt6-qtsvg-devel

Requires:       gocryptfs
Requires:       fuse3
Requires:       qt6-qtbase
Requires:       qt6-qtdeclarative
Requires:       qt6-qtsvg
Requires:       qt6-qtwayland
Requires:       xdg-desktop-portal
Requires:       hicolor-icon-theme
Requires:       lsof

%description
Personal Vault is a native Qt Quick desktop application for creating,
opening, unlocking, locking, and repairing gocryptfs encrypted vaults
without exposing passwords to process arguments, configuration files,
logs, or notifications.

%prep
%autosetup

%build
mkdir -p build
cd build
qmake-qt6 ../personal-vault.pro PREFIX=%{_prefix}
%make_build

%install
%make_install -C build INSTALL_ROOT=%{buildroot}

%files
%license LICENSE
%{_bindir}/personal-vault
%{_datadir}/applications/personal-vault.desktop
%{_datadir}/icons/hicolor/scalable/apps/personal-vault.svg
%{_datadir}/licenses/%{name}/LICENSE

%changelog
* Sat Dec 12 2026 Personal Vault Maintainers <dev@localhost> - 0.1.4-1
- Add option to keep the vault open on quit and keepOpenOnQuit setting
- Fix desktop notification action duplication and add Dismiss action
