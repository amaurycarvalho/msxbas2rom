Name: msxbas2rom
Version: 1.7.0
Release: 1%{?dist}
Summary: MSX-BASIC to ROM compiler

Group: Applications
License: GPL-3
URL: https://github.com/amaurycarvalho/msxbas2rom
Packager: amauryspires@gmail.com
Vendor: amauryspires@gmail.com

Source: msxbas2rom.tar.gz
BuildRoot: %{_tmppath}/%{name}-%{version}-buildroot
BuildArch: x86_64

%global debug_package %{nil}

%description
msxbas2rom is a command-line tool that converts MSX-BASIC source files into ROM format.

%prep

%setup -n bin/Release

%build

%install
mkdir -p %{buildroot}/usr/bin
install -m 0755 msxbas2rom %{buildroot}/usr/bin/msxbas2rom

%clean

%files
/usr/bin/msxbas2rom

%changelog
* Thu Dec 17 2026 Amaury Carvalho <amauryspires@gmail.com>
- Changelog: https://github.com/amaurycarvalho/msxbas2rom/blob/v1.7.0/CHANGELOG.md
