import React, { useCallback, useState } from 'react';

interface FileUploadProps {
  onFileSelect: (file: File) => void;
}

const FileUpload: React.FC<FileUploadProps> = ({ onFileSelect }) => {
  const [isDragOver, setIsDragOver] = useState(false);
  const [selectedFile, setSelectedFile] = useState<File | null>(null);

  const handleDrop = useCallback(
    (e: React.DragEvent<HTMLDivElement>) => {
      e.preventDefault();
      setIsDragOver(false);

      const files = Array.from(e.dataTransfer.files);
      const objFile = files.find(file => file.name.toLowerCase().endsWith('.obj'));

      if (objFile) {
        setSelectedFile(objFile);
        onFileSelect(objFile);
      } else {
        alert('Please upload a .obj file');
      }
    },
    [onFileSelect]
  );

  const handleFileInput = useCallback(
    (e: React.ChangeEvent<HTMLInputElement>) => {
      const file = e.target.files?.[0];
      if (file && file.name.toLowerCase().endsWith('.obj')) {
        setSelectedFile(file);
        onFileSelect(file);
      } else {
        alert('Please select a .obj file');
      }
    },
    [onFileSelect]
  );

  const handleDragOver = useCallback((e: React.DragEvent<HTMLDivElement>) => {
    e.preventDefault();
    setIsDragOver(true);
  }, []);

  const handleDragLeave = useCallback((e: React.DragEvent<HTMLDivElement>) => {
    e.preventDefault();
    setIsDragOver(false);
  }, []);


  return (
    <div className="upload-container">
      <div
        className={`upload-zone ${isDragOver ? 'drag-over' : ''}`}
        onDrop={handleDrop}
        onDragOver={handleDragOver}
        onDragLeave={handleDragLeave}
      >
        <div className="upload-content">
          <div className="upload-icon">📁</div>
          <p>Drag & drop your .obj file here</p>
          <p>or</p>
          <input
            type="file"
            accept=".obj"
            onChange={handleFileInput}
            id="file-input"
            style={{ display: 'none' }}
          />
          <label htmlFor="file-input" className="upload-button">
            Choose File
          </label>
        </div>
      </div>
      
      {selectedFile && (
        <div className="file-info">
          <h3>Selected File:</h3>
          <p><strong>Name:</strong> {selectedFile.name}</p>
          <p><strong>Size:</strong> {(selectedFile.size / 1024 / 1024).toFixed(2)} MB</p>
          <p style={{ color: '#666', fontStyle: 'italic' }}>File loaded! Use the "Upload to Service" button below to upload.</p>
        </div>
      )}
    </div>
  );
};

export default FileUpload;